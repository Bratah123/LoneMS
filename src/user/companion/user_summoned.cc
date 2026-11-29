#include "user/companion/user_summoned.h"

#include <array>
#include <cassert>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/calc_damage_summon.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/summoned_pool.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/script/user_conversation.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::user {

const game::summoned::Summoned* UserSummoned::CreateSummoned(
    const wz::SkillEntry& skill, const int32_t level,
    const game::skill::SkillUseRequest& request) {
  return CreateSummoned(skill, level, request,
                        game::summoned::GetDefaultSummonedType(skill));
}

const game::summoned::Summoned* UserSummoned::CreateSummoned(
    const wz::SkillEntry& skill, const int32_t level,
    const game::skill::SkillUseRequest& request,
    const game::summoned::SummonedType type) {
  if (user_.field() == nullptr || !request.summon || level < 1 ||
      std::cmp_greater(level, std::numeric_limits<uint8_t>::max())) {
    return nullptr;
  }
  static_cast<void>(RemoveSummoned(
      skill.skill_id(), game::summoned::SummonedLeaveType::kDefault));
  // CSummoned::PrepareActionLayer 0xD4FC65 draws a summon cast at a mob as it
  std::optional<game::summoned::SummonedShowMob> show_mob;
  if (const game::mob::Mob* mob =
          request.summon->target_mob_id != 0
              ? user_.field()->mob_pool().Find(request.summon->target_mob_id)
              : nullptr) {
    show_mob = game::summoned::SummonedShowMob{
        .template_id = static_cast<uint32_t>(mob->template_id()),
        .fly = mob->mob_template().fly_speed() > 0};
  }
  return user_.field()->summoned_pool().Create(
      *user_.field(), user_, skill, static_cast<uint8_t>(level),
      request.summon->position, type, game::summoned::SummonedClock::now(),
      std::nullopt, show_mob);
}

void UserSummoned::CreateCastSummoned(
    const wz::SkillEntry& skill, const int32_t level,
    const game::skill::SkillUseRequest& request) {
  const game::summoned::SummonedCastFunction cast =
      game::summoned::FindSummonedCast(skill.skill_id());
  if (cast == nullptr) {
    static_cast<void>(CreateSummoned(skill, level, request));
    return;
  }
  if (user_.field() == nullptr || !request.summon) {
    return;
  }
  const game::summoned::SummonedCast picked = cast(user_, skill, level);
  for (size_t index = 0; index < picked.ids().size(); ++index) {
    const int32_t skill_id = picked.ids()[index];
    const wz::SkillEntry* summoned = wz::SkillInfo::Get().GetSkill(skill_id);
    const std::optional<uint8_t> cast_level = picked.levels[index];
    const int32_t summoned_level = cast_level ? int32_t{*cast_level} : level;
    if (summoned == nullptr || !game::summoned::IsSummonedSkill(skill_id) ||
        AddSummoned(*summoned, summoned_level,
                    picked.positions[index].value_or(request.summon->position),
                    game::summoned::GetDefaultSummonedType(*summoned),
                    picked.bounds) == nullptr) {
      util::LogWarn("[User] {} cast {} could not create summon {}",
                    user_.character_id(), skill.skill_id(), skill_id);
    }
  }
}

const game::summoned::Summoned* UserSummoned::AddSummoned(
    const wz::SkillEntry& skill, const int32_t level,
    const game::summoned::SummonedPosition& position) {
  return AddSummoned(skill, level, position,
                     game::summoned::GetDefaultSummonedType(skill));
}

const game::summoned::Summoned* UserSummoned::AddSummoned(
    const wz::SkillEntry& skill, const int32_t level,
    const game::summoned::SummonedPosition& position,
    const game::summoned::SummonedType type,
    const std::optional<game::summoned::SummonedBounds>& bounds) {
  if (user_.field() == nullptr || level < 1 ||
      std::cmp_greater(level, std::numeric_limits<uint8_t>::max())) {
    return nullptr;
  }
  return user_.field()->summoned_pool().Create(
      *user_.field(), user_, skill, static_cast<uint8_t>(level), position, type,
      game::summoned::SummonedClock::now(), bounds);
}

bool UserSummoned::RemoveSummonedById(
    const game::field::ObjectId summoned_id,
    const game::summoned::SummonedLeaveType leave) {
  if (user_.field() == nullptr) {
    return false;
  }
  const std::optional<game::field::RemovedSummoned> removed =
      user_.field()->summoned_pool().RemoveOwnedById(
          user_.character_id(), summoned_id, leave, user_.field()->user_pool());
  if (!removed) {
    return false;
  }
  OnSummonedRemoved(removed->summoned, removed->leave);
  return true;
}

bool UserSummoned::RemoveSummoned(
    const int32_t skill_id, const game::summoned::SummonedLeaveType leave) {
  if (user_.field() == nullptr) {
    return false;
  }
  game::field::RemovedSummonedList removed;
  const size_t count = user_.field()->summoned_pool().RemoveOwned(
      user_.character_id(), skill_id, leave, user_.field()->user_pool(),
      removed);
  for (const game::field::RemovedSummoned& left :
       std::span(removed).first(count)) {
    OnSummonedRemoved(left.summoned, left.leave);
  }
  return count > 0;
}

void UserSummoned::RemoveAllSummoned(
    const game::summoned::SummonedLeaveType leave) {
  static_cast<void>(RemoveSummoned(game::field::kAllSummonedSkills, leave));
  DropCarriedSummoned(leave);
}

const game::summoned::Summoned* UserSummoned::FindSummoned(
    const int32_t skill_id) const {
  if (user_.field() == nullptr) {
    return nullptr;
  }
  return std::as_const(*user_.field())
      .summoned_pool()
      .FindOwned(user_.character_id(), skill_id);
}

bool UserSummoned::SetSummonedType(const int32_t skill_id,
                                   const game::summoned::SummonedType type) {
  if (user_.field() == nullptr) {
    return false;
  }
  game::summoned::Summoned* summoned =
      user_.field()->summoned_pool().FindOwned(user_.character_id(), skill_id);
  if (summoned == nullptr) {
    return false;
  }
  summoned->ChangeType(type);
  // CSummoned::ChangeType 0xD63520 runs CSummoned::Init again for the type
  summoned->set_attack_damage(game::combat::GetSummonedInitDamage(
      game::combat::CharacterDataSkillSource(user_.character_data()), skill_id,
      summoned->skill_level(),
      static_cast<int32_t>(std::to_underlying(type.assist_type))));
  return true;
}

bool UserSummoned::StickSummoned(const game::field::ObjectId summoned_id,
                                 const game::summoned::SummonedType type,
                                 const uint32_t mob_id) {
  if (user_.field() == nullptr) {
    return false;
  }
  game::summoned::Summoned* summoned =
      user_.field()->summoned_pool().Find(summoned_id);
  if (summoned == nullptr || summoned->owner_id() != user_.character_id()) {
    return false;
  }
  summoned->ChangeType(type);
  summoned->set_target_mob_id(mob_id);
  // CSummoned::OnAttackDone 0xD473E2 switches the assist type it attacks with
  summoned->set_attack_damage(game::combat::GetSummonedInitDamage(
      game::combat::CharacterDataSkillSource(user_.character_data()),
      summoned->skill_id(), summoned->skill_level(),
      static_cast<int32_t>(std::to_underlying(type.assist_type))));
  return true;
}

void UserSummoned::OnSummonedRemoved(
    const game::summoned::Summoned& summoned,
    const game::summoned::SummonedLeaveType leave) {
  game::skill::SkillEventData data;
  data.subject_skill_id = summoned.skill_id();
  data.summoned_removed = {.summoned = &summoned, .leave = leave};
  game::skill::RunSkillEvents(user_, game::skill::SkillEvent::kSummonedRemoved,
                              data);
}

void UserSummoned::OnSummonedAssistAttackDone(
    const game::summoned::Summoned& summoned) {
  game::skill::SkillEventData data;
  data.subject_skill_id = summoned.skill_id();
  game::skill::RunSkillEvents(
      user_, game::skill::SkillEvent::kSummonedAssistAttackDone, data);
}

void UserSummoned::OnSummonedDecoyHit(
    const game::field::SummonedDecoyHit& hit) {
  if (user_.field() == nullptr) {
    return;
  }
  const game::summoned::Summoned* summoned = FindSummoned(hit.skill_id);
  if (hit.taken > 0 && summoned != nullptr &&
      summoned->id() == hit.summoned_id) {
    game::skill::SkillEventData data;
    data.subject_skill_id = hit.skill_id;
    data.summoned_hit = {
        .summoned = summoned, .mob_id = hit.mob_id, .damage = hit.taken};
    game::skill::RunSkillEvents(user_, game::skill::SkillEvent::kSummonedHit,
                                data);
  }
  if (hit.dead) {
    std::ignore = RemoveSummoned(
        hit.skill_id, game::summoned::SummonedLeaveType::kSummonedDead);
  }
}

void UserSummoned::DropCarriedSummoned(
    const game::summoned::SummonedLeaveType leave) {
  const std::vector<game::summoned::Summoned> dropped =
      std::exchange(carried_summoned_, {});
  for (const game::summoned::Summoned& summoned : dropped) {
    OnSummonedRemoved(summoned, leave);
  }
}

bool UserSummoned::AddFollower(const wz::SkillEntry& skill) {
  constexpr int32_t kFollowerSkillLevel = 1;
  constexpr size_t kMaxFollowers = 4;
  std::erase_if(follower_skills_, [this](const int32_t skill_id) {
    return FindSummoned(skill_id) == nullptr;
  });
  if (user_.field() == nullptr || follower_skills_.size() >= kMaxFollowers ||
      FindSummoned(skill.skill_id()) != nullptr) {
    return false;
  }
  constexpr uint8_t kMoveActionFacingLeftBit = 1;
  const FieldPosition& at = user_.position();
  const game::summoned::SummonedPosition position{
      .x = at.x,
      .y = at.y,
      .foothold = at.foothold,
      .left = (at.move_action & kMoveActionFacingLeftBit) != 0};
  if (AddSummoned(skill, kFollowerSkillLevel, position) == nullptr) {
    return false;
  }
  follower_skills_.push_back(skill.skill_id());
  return true;
}

void UserSummoned::RemoveFollowers() {
  for (const int32_t skill_id : std::exchange(follower_skills_, {})) {
    static_cast<void>(
        RemoveSummoned(skill_id, game::summoned::SummonedLeaveType::kDefault));
  }
}

UserSummoned::UserSummoned(User& user) : user_(user) {}

}  // namespace lonems::user
