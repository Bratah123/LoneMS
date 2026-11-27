#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "game/constants/mob/mob_skill_constants.h"
#include "game/field/field.h"
#include "game/field/field_pools.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_skill.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

bool Field::ApplyMobUserSkillCall(user::User& user, const ObjectId caster,
                                  const wz::MobSkillLevelData& call,
                                  const FieldClock::time_point now) {
  const int32_t skill = call.x;
  const int32_t level = call.y;
  const wz::MobSkillLevelData* data = mob::GetUsableDiseaseLevel(skill, level);
  if (data == nullptr) {
    return false;
  }
  const bool restrains =
      skill == mob::MobSkillIdValue(mob::MobSkillId::kRestraint);
  if (restrains &&
      (user_restraints_.full() ||
       mob::IsRestrainedByMobSkill(user.buffs().temporary_stats()))) {
    return false;
  }
  if (!ApplyMobDisease(user, skill, level, now, false, caster)) {
    return false;
  }
  const stat::TemporaryStatEntry* held =
      user.buffs().temporary_stats().Get(stat::CharacterTemporaryStat::kStun);
  if (!restrains || held == nullptr) {
    return true;
  }
  UserRestraint restraint;
  restraint.character_id = user.character_id();
  restraint.hits_left = 1;
  restraint.expire = held->expire;
  const wz::MobTemplate* bomb =
      data->summons.empty()
          ? nullptr
          : wz::MobInfo::Get().GetMobTemplate(data->summons.front());
  if (bomb != nullptr) {
    // The mob the level summons stands for the hits that free its user
    restraint.hits_left = static_cast<int32_t>(std::clamp<int64_t>(
        bomb->max_hp(), 1, constants::kMaxUserRestraintHits));
    mob::MobSkillPlan plan;
    plan.family = mob::MobSkillFamily::kSummon;
    plan.summons[0] =
        mob::MobSkillPlanSummon{.template_id = bomb->template_id(),
                                .x = user.position().x,
                                .y = user.position().y,
                                .fallback_x = user.position().x};
    plan.summon_count = 1;
    plan.summon_effect = mob::GetMobSummonEffect(*data);
    static_cast<void>(
        SpawnSummons(caster, plan, std::span(&restraint.mob_id, 1)));
  }
  static_cast<void>(user_restraints_.TryPush(restraint));
  util::LogDebug(
      "[MobSkill] Field {} mob {} restrained {} with {}/{}, mob {}, {} hits "
      "free it",
      field_id(), caster, restraint.character_id, skill, level,
      restraint.mob_id, restraint.hits_left);
  return true;
}

void Field::UpdateUserRestraints(const FieldClock::time_point now) {
  for (size_t index = user_restraints_.size(); index-- > 0;) {
    const UserRestraint restraint = user_restraints_[index];
    user::User* user = user_pool_.Find(restraint.character_id);
    const bool present = user != nullptr && !user->dead();
    const bool held =
        present && mob::IsRestrainedByMobSkill(user->buffs().temporary_stats());
    const bool mob_alive = restraint.mob_id == 0 ||
                           pools_->mob_pool.Find(restraint.mob_id) != nullptr;
    const bool expired = now >= restraint.expire;
    if (held && mob_alive && !expired) {
      continue;
    }
    user_restraints_.EraseUnordered(&user_restraints_[index]);
    if (held && !expired) {
      user->buffs().ResetTemporaryStatByStat(
          stat::CharacterTemporaryStat::kStun);
    }
    if (restraint.mob_id != 0 && mob_alive) {
      static_cast<void>(RemoveMob(restraint.mob_id,
                                  present && expired
                                      ? mob::MobLeaveType::kSelfDestruct
                                      : mob::MobLeaveType::kRemove,
                                  now));
    }
    std::string_view why = "mob removed";
    if (!present) {
      why = "user gone";
    } else if (expired) {
      why = "time ran out";
    } else if (mob_alive) {
      why = "stat removed";
    }
    util::LogDebug("[MobSkill] Field {} restraint of {} ended: {}", field_id(),
                   restraint.character_id, why);
  }
}

bool Field::OnUserAttackAffectedUser(const user::User& attacker,
                                     const uint32_t target_id,
                                     const FieldClock::time_point now) {
  UserRestraint* restraint = std::ranges::find(user_restraints_, target_id,
                                               &UserRestraint::character_id);
  if (restraint == user_restraints_.end() ||
      target_id == attacker.character_id() || attacker.dead()) {
    return false;
  }
  user::User* target = user_pool_.Find(target_id);
  if (target == nullptr || target->dead() ||
      !mob::IsRestrainedByMobSkill(target->buffs().temporary_stats())) {
    return false;
  }
  if (restraint->last_attacker == attacker.character_id() &&
      now - restraint->last_hit < constants::kUserRestraintHitInterval) {
    return false;
  }
  restraint->last_attacker = attacker.character_id();
  restraint->last_hit = now;
  if (--restraint->hits_left > 0) {
    util::LogDebug("[MobSkill] Field {} {} hit the restraint of {}, {} left",
                   field_id(), attacker.character_id(), target_id,
                   restraint->hits_left);
    return true;
  }
  const ObjectId mob_id = restraint->mob_id;
  user_restraints_.EraseUnordered(restraint);
  target->buffs().ResetTemporaryStatByStat(stat::CharacterTemporaryStat::kStun);
  if (mob_id != 0) {
    static_cast<void>(RemoveMob(mob_id, mob::MobLeaveType::kDie, now));
  }
  util::LogDebug("[MobSkill] Field {} {} freed {} from the restraint",
                 field_id(), attacker.character_id(), target_id);
  return true;
}

}  // namespace lonems::game::field
