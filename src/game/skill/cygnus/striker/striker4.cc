#include <array>
#include <chrono>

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
#include "user/combat/user_skills.h"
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
LONEMS_SKILL_BUFF(SkillId::kStriker4ArcCharger,
                  {stat::CharacterTemporaryStat::kShadowPartner,
                   wz::SkillField::kX})

LONEMS_SKILL_HANDLER(SkillId::kStriker4SpeedInfusion) {
  ApplySpeedInfusion(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kStriker4GloryOfTheGuardians) {
  ApplyGloryOfTheGuardians(user, skill, level);
}

// Its text: Gale's cooldown and stack need removed, x ignore DEF per stack
LONEMS_SKILL_HANDLER(SkillId::kStriker4PrimalBolt) {
  static constexpr std::array<SkillStat, 2> kRows = {{
      {stat::CharacterTemporaryStat::kStrikerHyperElectric,
       constants::kPrimalBoltActive},
      {stat::CharacterTemporaryStat::kIndieDamR, wz::SkillField::kIndieDamR},
  }};
  SetSkillStats(user, skill, level, kRows);
  const std::chrono::steady_clock::time_point cast =
      std::chrono::steady_clock::now();
  for (const SkillId spend : kLightningSpendSkills) {
    if (user.skills().IsSkillCoolingDown(SkillIdValue(spend), cast)) {
      user.skills().SetSkillCooltime(SkillIdValue(spend), 0, cast);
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
