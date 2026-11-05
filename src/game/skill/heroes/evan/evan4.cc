#include <chrono>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill_id.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

// Its text: a prop roll freezes a normal target for time s
LONEMS_ATTACK_HANDLER(SkillId::kEvan4IceBreath) {
  const mob::MobTemporaryStatEntry freeze{
      .stat = mob::MobStatFlag::kFreeze,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&freeze, 1), skill.prop(), false);
}

}  // namespace lonems::game::skill
