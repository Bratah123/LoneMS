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
  SetHitMobStat(user, result, mob::MobStatFlag::kFreeze, kSkillMobStatusActive,
                request.skill_id, std::chrono::seconds(skill.time()),
                skill.prop(), false);
}

}  // namespace lonems::game::skill
