#include <chrono>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/resistance/battle_mage/battle_mage.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/user.h"

namespace lonems::game::skill {

LONEMS_SKILL_HANDLER(SkillId::kBMage2DrainingAura) {
  CastBMageAura(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kBMage2StaffBoost) {
  ApplyWeaponBooster(user, skill, level);
}

// Its text: stuns every enemy it pulls for time s. Not used on bosses
LONEMS_ATTACK_HANDLER(SkillId::kBMage2DarkChain) {
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), kSkillPropAlways, false);
  SetDarknessEmblem(user, result, request.skill_id);
}

}  // namespace lonems::game::skill
