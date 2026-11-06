#include <chrono>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

// DoActiveSkill_BoundJump 0x1548520 sends it once per jump chain
LONEMS_SKILL_HANDLER(SkillId::kCannonShooterMonkeyPush) {}

// Its text: slows on prop for time seconds, bosses too
LONEMS_ATTACK_HANDLER(SkillId::kCannonShooterBlastBack) {
  const mob::MobTemporaryStatEntry slow{
      .stat = mob::MobStatFlag::kSpeed,
      .value = skill.z(),
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&slow, 1), skill.prop(), true);
}

}  // namespace lonems::game::skill
