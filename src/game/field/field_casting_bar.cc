#include <chrono>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <variant>

#include "game/constants/mob/mob_constants.h"
#include "game/constants/mob/mob_skill_constants.h"
#include "game/field/field.h"
#include "game/field/field_pools.h"
#include "game/field/mob_attack_guard.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_casting_bar.h"
#include "game/mob/mob_skill.h"
#include "net/packets/field/mob_pool_packet.h"
#include "util/log.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

bool Field::StartMobCastingBar(const ObjectId mob_id, const uint8_t slot,
                               const FieldClock::time_point now) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() || mob->casting_bar().running()) {
    return false;
  }
  const wz::MobSkillLevelData* data =
      mob::FindMobCastingBarLevel(mob->mob_template(), slot);
  if (data == nullptr || data->casting_time <= 0) {
    return false;
  }
  const std::chrono::milliseconds casting(data->casting_time);
  const bool hide_bar = data->casting_bar_hide != 0;
  mob->mutable_casting_bar().Start(mob::MobCastingBreakRule::kDamageOrStatus,
                                   slot, casting, 0, now, hide_bar);
  user_pool_.Broadcast(net::packets::mob_pool::MobCastingBarStart(
      mob_id, net::packets::mob_pool::MobCastingBarStartOf(casting, hide_bar)));
  pools_->mob_pool.RefreshDeadline(mob_id);
  util::LogDebug("[Field {}] mob {} ({}) shows casting bar slot {} for {} ms",
                 field_id(), mob_id, mob->template_id(), slot,
                 casting.count());
  return true;
}

bool Field::StartWzMobCastingBar(const ObjectId mob_id,
                                 const mob::MobSkillSlot& slot,
                                 const FieldClock::time_point now) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() || mob->behavior() != nullptr ||
      !mob->casting_bar().ReadyToStart(now)) {
    return false;
  }
  const std::expected<mob::MobCastingBarPlan, mob::MobCastingBarPlanError>
      plan = mob::PlanMobCastingBar(mob->mob_template(), slot.index);
  const wz::MobSkillLevelData* data =
      mob::FindMobCastingBarLevel(mob->mob_template(), slot.index);
  if (!plan || data == nullptr) {
    return false;
  }
  mob->mutable_skill_state().OnCast(
      slot, mob->mob_template().skills()[slot.index], *data, now);
  mob->mutable_casting_bar().Start(mob::MobCastingBreakRule::kCancleType,
                                   plan->slot, plan->casting,
                                   plan->cancle_type_mask, now, plan->hide_bar);
  user_pool_.Broadcast(net::packets::mob_pool::MobCastingBarStart(
      mob_id, net::packets::mob_pool::MobCastingBarStartOf(plan->casting,
                                                           plan->hide_bar)));
  pools_->mob_pool.RefreshDeadline(mob_id);
  util::LogDebug(
      "[Field {}] mob {} ({}) starts casting bar 214/{} (slot {}) for {} ms",
      field_id(), mob_id, mob->template_id(), plan->level, plan->slot,
      plan->casting.count());
  return true;
}

bool Field::EndMobCastingBar(const ObjectId mob_id, const bool success,
                             const mob::MobCastingFollowUp& follow_up,
                             const FieldClock::time_point now) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return false;
  }
  const bool shown = mob->casting_bar().running();
  const bool scripted = mob->behavior() != nullptr;
  mob->mutable_casting_bar().Stop(now);
  net::packets::mob_pool::MobCastingBarEndInfo end{.success = success};
  if (follow_up.kind == mob::MobCastingFollowUpKind::kAttack &&
      follow_up.index < mob->mob_template().attacks().size()) {
    end.kind = mob::MobCastingFollowUpKind::kAttack;
    end.attack_index = follow_up.index;
    const FieldClock::time_point until =
        now + constants::kForcedMobAttackWindow;
    mob->ArmForcedAttack(follow_up.index, until);
    mob->mutable_casting_bar().AwaitFollowUpAttack(follow_up.index, until);
    if (mob->geometry() != nullptr) {
      MobAttackGuardOf().ArmFsmAttack(*mob, until);
    }
  } else if (const std::optional<mob::MobSkillSlot> slot =
                 follow_up.kind == mob::MobCastingFollowUpKind::kSkill
                     ? mob::MakeMobSkillSlot(mob->mob_template(),
                                             follow_up.index, scripted)
                     : std::nullopt;
             slot.has_value()) {
    end.kind = mob::MobCastingFollowUpKind::kSkill;
    end.skill_id = slot->skill;
    end.skill_level = slot->level;
    const std::optional<uint16_t> sent_ctrl_sn =
        shown ? mob->controller_move_sn() : std::nullopt;
    mob->mutable_skill_state().SetPending(
        mob::MobSkillCommand{.slot = *slot,
                             .issued = now,
                             .forced = true,
                             .sent_ctrl_sn = sent_ctrl_sn,
                             .scripted = scripted,
                             .sent_by_casting_bar = shown});
  }
  if (shown) {
    user_pool_.Broadcast(
        net::packets::mob_pool::MobCastingBarEnd(mob_id, end));
  }
  pools_->mob_pool.RefreshDeadline(mob_id);
  util::LogDebug(
      "[Field {}] mob {} ({}) casting bar {}: follow-up kind {} index {}{}",
      field_id(), mob_id, mob->template_id(),
      success ? "succeeded" : "failed", static_cast<int32_t>(end.kind),
      follow_up.index, shown ? "" : " (no bar was shown)");
  return true;
}

void Field::FinishWzMobCastingBar(const ObjectId mob_id, const bool success,
                                  const FieldClock::time_point now) {
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() || !mob->casting_bar().running() ||
      mob->casting_bar().rule() != mob::MobCastingBreakRule::kCancleType) {
    return;
  }
  const std::expected<mob::MobCastingBarPlan, mob::MobCastingBarPlanError>
      plan = mob::PlanMobCastingBar(mob->mob_template(),
                                    mob->casting_bar().slot());
  const mob::MobCastingFollowUp follow_up =
      plan ? (success ? plan->succeed : plan->failed).Pick(rng())
           : mob::MobCastingFollowUp{};
  static_cast<void>(EndMobCastingBar(mob_id, success, follow_up, now));
}

void Field::UpdateMobCastingBar(const ObjectId mob_id,
                                const FieldClock::time_point now) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() || !mob->casting_bar().running() ||
      now < mob->casting_bar().deadline()) {
    return;
  }
  if (mob->casting_bar().rule() == mob::MobCastingBreakRule::kCancleType) {
    FinishWzMobCastingBar(mob_id, true, now);
    return;
  }
  util::LogDebug(
      "[Field {}] mob {} ({}): its behavior never ended casting bar slot {}",
      field_id(), mob_id, mob->template_id(), mob->casting_bar().slot());
  mob->mutable_casting_bar().Stop(now);
}

void Field::BreakMobCastingBarOnHit(const ObjectId mob_id,
                                    const int32_t skill_id,
                                    const FieldClock::time_point now) {
  if (skill_id <= 0) {
    return;
  }
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() || !mob->casting_bar().running()) {
    return;
  }
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  if (skill == nullptr ||
      !mob->casting_bar().BreaksOnPlayerSkill(skill->cancle_type_mask())) {
    return;
  }
  util::LogDebug("[Field {}] skill {} breaks the casting bar of mob {} ({})",
                 field_id(), skill_id, mob_id, mob->template_id());
  FinishWzMobCastingBar(mob_id, false, now);
}

bool Field::ApplyMobCastingBarAction(const mob::MobAction& action,
                                     const FieldClock::time_point now) {
  if (const auto* start =
          std::get_if<mob::StartCastingBarAction>(&action.body)) {
    if (!StartMobCastingBar(action.source, start->slot, now)) {
      util::LogWarn("[MobAI] Field {}: {} StartCastingBar slot {} on mob {} "
                    "refused",
                    field_id(), action.behavior, start->slot, action.source);
    }
    return true;
  }
  if (const auto* end = std::get_if<mob::EndCastingBarAction>(&action.body)) {
    if (!EndMobCastingBar(action.source, end->success, end->follow_up, now)) {
      util::LogDebug("[MobAI] Field {}: {} EndCastingBar on mob {}: the mob "
                     "is gone",
                     field_id(), action.behavior, action.source);
    }
    return true;
  }
  return false;
}

}
