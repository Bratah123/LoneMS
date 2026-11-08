#include <chrono>
#include <cstdint>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/job/job.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill_id.h"
#include "game/skill/zero/zero.h"
#include "game/skill/zero/zero_book.h"
#include "user/user.h"

namespace lonems::game::skill {

namespace {

// A tag assist (the CP 105 Zero byte) is the standby form's attack
[[nodiscard]] bool AttackedAsBeta(const user::User& user,
                                  const combat::AttackRequest& request) {
  return IsZeroBetaMain(user) != (request.zero_tag != 0);
}

}  // namespace

bool IsZeroAlphaAttack(const user::User& user,
                       const combat::AttackRequest& request) {
  if (IsZeroAlphaSkill(request.skill_id) || IsZeroBetaSkill(request.skill_id)) {
    return IsZeroAlphaSkill(request.skill_id);
  }
  return job::IsZeroJob(user.character_data().character_stat().job) &&
         !AttackedAsBeta(user, request);
}

bool IsZeroBetaAttack(const user::User& user,
                      const combat::AttackRequest& request) {
  if (IsZeroAlphaSkill(request.skill_id) || IsZeroBetaSkill(request.skill_id)) {
    return IsZeroBetaSkill(request.skill_id);
  }
  return job::IsZeroJob(user.character_data().character_stat().job) &&
         AttackedAsBeta(user, request);
}

// Its text: the shock wave stuns at prop % for time s
LONEMS_ATTACK_HANDLER(SkillId::kZero1AirRiotShockWave) {
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), skill.prop(), false);
}

}  // namespace lonems::game::skill
