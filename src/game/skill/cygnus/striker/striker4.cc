#include <array>
#include <chrono>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/constants/skill/skill_constants.h"
#include "game/skill/cygnus/cygnus.h"
#include "game/skill/cygnus/striker/striker.h"
#include "game/skill/explorer/pirate/pirate.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

LONEMS_ATTACK_GATE(SkillId::kStriker4Typhoon) {
  return CheckLightningSpendGate(user, skill);
}

LONEMS_SKILL_COOLTIME(SkillId::kStriker4Typhoon) {
  return GetLightningSpendCooltime(user, skill, level);
}

LONEMS_ATTACK_HANDLER(SkillId::kStriker4Typhoon) {
  SpendLightningStacksIntoDamage(user, request, skill);
}

// get_shadow_parter_skillid 0xD0758A copies each line at n percent
LONEMS_SKILL_HANDLER(SkillId::kStriker4ArcCharger) {
  const stat::TemporaryStatEntry partner =
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kShadowPartner,
                             skill.GetLevelData(level).x(), skill, level,
                             stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&partner, 1));
}

LONEMS_SKILL_HANDLER(SkillId::kStriker4SpeedInfusion) {
  ApplySpeedInfusion(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kStriker4GloryOfTheGuardians) {
  ApplyGloryOfTheGuardians(user, skill, level);
}

// Its text: Gale's cooldown and stack need removed, x ignore DEF per stack
LONEMS_SKILL_HANDLER(SkillId::kStriker4PrimalBolt) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(
          stat::CharacterTemporaryStat::kStrikerHyperElectric,
          constants::kPrimalBoltActive, skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndieDamR,
                             skill.GetLevelData(level).indie_dam_r(), skill,
                             level, now),
  };
  user.SetTemporaryStat(entries);
  const std::chrono::steady_clock::time_point cast =
      std::chrono::steady_clock::now();
  for (const SkillId spend : kLightningSpendSkills) {
    if (user.IsSkillCoolingDown(SkillIdValue(spend), cast)) {
      user.SetSkillCooltime(SkillIdValue(spend), 0, cast);
    }
  }
  ResendLightningStacks(user);
}

// The stack goes back to Lightning Elemental's ignore DEF per stack
LONEMS_SKILL_EVENT(SkillId::kStriker4PrimalBolt,
                   SkillEvent::kTemporaryStatEnded) {
  ResendLightningStacks(user);
}

}  // namespace lonems::game::skill
