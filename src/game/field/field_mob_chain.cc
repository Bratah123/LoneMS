#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include "game/constants/mob/mob_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/field.h"
#include "game/field/field_pools.h"
#include "game/mob/mob.h"
#include "game/mob/mob_skill.h"
#include "net/packets/field/mob_pool_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

namespace {

constexpr std::chrono::seconds kMobChainLogQuiet{5};

[[nodiscard]] FieldClock::time_point MobChainStepHitsUntil(
    const wz::MobAttackInfo& attack, const FieldClock::time_point now) {
  return now + mob::MobAttackShowLength(attack) +
         constants::kMobChainStepHitSlack;
}

[[nodiscard]] const wz::MobAttackInfo* FindMobChainAttack(
    const mob::Mob& mob, const int32_t attack_index) {
  const std::span<const wz::MobAttackInfo> attacks =
      mob.mob_template().attacks();
  if (attack_index < 0 || !std::cmp_less(attack_index, attacks.size())) {
    return nullptr;
  }
  return &attacks[static_cast<size_t>(attack_index)];
}

}  // namespace

bool Field::SetMobAttackBlock(const ObjectId mob_id, const uint32_t attack_mask,
                              const FieldClock::time_point now) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return false;
  }
  if (mob->SetAttackBlock(attack_mask, now) &&
      mob->mob_template().use_reaction() != 0) {
    user_pool_.Broadcast(
        net::packets::mob_pool::MobAttackBlock(mob_id, attack_mask));
  }
  return true;
}

bool Field::TakeMobChainLog(const FieldClock::time_point now) {
  if (now < mob_chain_log_after_) {
    return false;
  }
  mob_chain_log_after_ = now + kMobChainLogQuiet;
  return true;
}

bool Field::AcceptsMobAttackStep(const user::User& controller, mob::Mob& mob,
                                 const int32_t attack_index,
                                 const FieldClock::time_point now) {
  const wz::MobAttackInfo* attack = FindMobChainAttack(mob, attack_index);
  if (attack == nullptr) {
    return true;
  }
  const FieldClock::time_point hits_until = MobChainStepHitsUntil(*attack, now);
  if (mob.TakeAttackChainStep(attack_index, hits_until)) {
    return true;
  }
  if (attack->only_after_attack == 0) {
    return true;
  }
  if (attack->only_fsm != 0 || mob.TakeForcedAttack(attack_index, now)) {
    mob.OpenAttackStepHits(attack_index, hits_until);
    return true;
  }
  mob.MarkRefusedAttack(attack_index, hits_until);
  if (TakeMobChainLog(now)) {
    util::LogWarn(
        "[Field {}] mob {} ({}) onlyAfterAttack attack {} by {} refused: not "
        "queued",
        field_id(), mob.object_id(), mob.template_id(), attack_index,
        controller.character_id());
  }
  return false;
}

bool Field::IsMobAttackCooling(const user::User& controller,
                               const mob::Mob& mob, const int32_t attack_index,
                               const FieldClock::time_point now) {
  const wz::MobAttackInfo* attack = FindMobChainAttack(mob, attack_index);
  if (attack == nullptr || attack->cooltime <= 0 ||
      !mob.IsAttackCooling(attack_index, now)) {
    return false;
  }
  if (TakeMobChainLog(now)) {
    util::LogWarn(
        "[Field {}] mob {} ({}) attack {} by {} within its {} ms cooltime: "
        "not chained, no callSkills",
        field_id(), mob.object_id(), mob.template_id(), attack_index,
        controller.character_id(), attack->cooltime);
  }
  return true;
}

void Field::StartMobAttackCooltime(mob::Mob& mob, const int32_t attack_index,
                                   const FieldClock::time_point now) {
  const wz::MobAttackInfo* attack = FindMobChainAttack(mob, attack_index);
  if (attack == nullptr || attack->cooltime <= 0) {
    return;
  }
  mob.StartAttackCooltime(attack_index,
                          std::chrono::milliseconds(attack->cooltime), now);
}

void Field::SendMobAfterAttack(const user::User& controller, mob::Mob& mob,
                               const int32_t next_attack,
                               const uint32_t trigger_action,
                               const bool step_left,
                               const FieldClock::time_point now) {
  if (FindMobChainAttack(mob, next_attack) == nullptr ||
      mob.IsAttackBlocked(next_attack) ||
      mob.IsAttackCooling(next_attack, now)) {
    return;
  }
  controller.socket().SendPacket(net::packets::mob_pool::MobSetAfterAttack(
      mob.object_id(), static_cast<int16_t>(next_attack), trigger_action,
      step_left ? 1 : 0));
  mob.QueueAttackChain(next_attack, now);
}

void Field::ChainMobAttack(const user::User& controller, mob::Mob& mob,
                           const int32_t attack_index, const bool attack_left,
                           const FieldClock::time_point now) {
  const wz::MobAttackInfo* attack = FindMobChainAttack(mob, attack_index);
  if (attack == nullptr || attack->after_attack == wz::kNoMobAfterAttack) {
    return;
  }
  SendMobAfterAttack(controller, mob, attack->after_attack,
                     mob::kFirstMobAttackMoveAction +
                         static_cast<uint32_t>(attack_index),
                     attack_left, now);
}

void Field::ChainMobSkill(const user::User& controller, mob::Mob& mob,
                          const wz::MobSkillInfo& entry, const bool skill_left,
                          const FieldClock::time_point now) {
  if (entry.after_attack == wz::kNoMobAfterAttack) {
    return;
  }
  SendMobAfterAttack(controller, mob, entry.after_attack,
                     mob::GetMobSkillMoveAction(entry), skill_left, now);
}

void Field::QueueMobCallSkills(mob::Mob& mob, const int32_t attack_index,
                               const bool attack_left,
                               const FieldClock::time_point now) {
  const wz::MobAttackInfo* attack = FindMobChainAttack(mob, attack_index);
  if (attack == nullptr || attack->call_skill_count == 0) {
    return;
  }
  for (const wz::MobAttackCallSkill& call : attack->call_skill_list()) {
    if (!mob::IsMobCallSkillApplicable(call.skill, call.level)) {
      continue;
    }
    if (pending_mob_call_skill_count_ == pending_mob_call_skills_.size()) {
      if (TakeMobChainLog(now)) {
        util::LogWarn(
            "[Field {}] mob {} callSkill {} level {} dropped: {} call skills "
            "pending",
            field_id(), mob.object_id(), call.skill, call.level,
            pending_mob_call_skills_.size());
      }
      continue;
    }
    pending_mob_call_skills_[pending_mob_call_skill_count_++] =
        PendingMobCallSkill{
            .mob_id = mob.object_id(),
            .skill = call.skill,
            .level = call.level,
            .left = attack_left,
            .due = now + std::chrono::milliseconds(call.delay_ms)};
  }
}

void Field::UpdatePendingMobCallSkills(const FieldClock::time_point now) {
  if (pending_mob_call_skill_count_ == 0) {
    return;
  }
  std::array<PendingMobCallSkill, constants::kMaxQueuedCallSkills> due{};
  size_t due_count = 0;
  for (size_t index = pending_mob_call_skill_count_; index > 0; --index) {
    if (pending_mob_call_skills_[index - 1].due <= now) {
      due[due_count++] = pending_mob_call_skills_[index - 1];
      pending_mob_call_skills_[index - 1] =
          pending_mob_call_skills_[--pending_mob_call_skill_count_];
    }
  }
  std::ranges::sort(std::span(due).first(due_count), {},
                    &PendingMobCallSkill::due);
  for (const PendingMobCallSkill& pending : std::span(due).first(due_count)) {
    ApplyMobCallSkill(pending, now);
  }
}

void Field::ApplyMobCallSkill(const PendingMobCallSkill& pending,
                              const FieldClock::time_point now) {
  const mob::Mob* mob = pools_->mob_pool.Find(pending.mob_id);
  if (mob == nullptr || mob->dead()) {
    return;
  }
  if (Encounter* encounter = running_encounter()) {
    EncounterContext context(*instance_, now);
    if (!encounter->AllowCallSkill(context, *mob, field_id(), pending.skill,
                                   pending.level)) {
      return;
    }
    mob = pools_->mob_pool.Find(pending.mob_id);
    if (mob == nullptr || mob->dead()) {
      return;
    }
  }
  const mob::MobSkillCast cast{
      .slot = mob::MakeMobCallSkillSlot(pending.skill, pending.level),
      .left = pending.left,
      .x = mob->x(),
      .y = mob->y()};
  static_cast<void>(OnMobSkill(pending.mob_id, cast, now));
}

void Field::ForgetMobCallSkills(const ObjectId mob_id) {
  for (size_t index = pending_mob_call_skill_count_; index > 0; --index) {
    if (pending_mob_call_skills_[index - 1].mob_id == mob_id) {
      pending_mob_call_skills_[index - 1] =
          pending_mob_call_skills_[--pending_mob_call_skill_count_];
    }
  }
}

}  // namespace lonems::game::field
