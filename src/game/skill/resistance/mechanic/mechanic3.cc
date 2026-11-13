#include <array>
#include <optional>
#include <string_view>

#include "game/combat/attack_handler.h"
#include "game/field/field.h"
#include "game/skill/explorer/pirate/pirate.h"
#include "game/skill/resistance/mechanic/mechanic.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

LONEMS_SKILL_USE_GATE(kTankMechMode) { return CheckMechanicModeCast(user); }

// The cast is not exclusive: the generic refusal's LP 44 changes nothing
LONEMS_SKILL_HANDLER(kTankMechMode) { SetMechanicMode(user, skill, level); }

// TryDoingRepeatSkill sends the siege CP 106 only while the mode is Tank
LONEMS_ATTACK_GATE(kTankMechMode) {
  if (!IsTankMechMode(user)) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "a siege shot outside the Tank mode"};
  }
  return {};
}

LONEMS_SKILL_USE_GATE(SkillId::kMechanic3AdvancedHomingBeacon) {
  return CheckHomingBeaconCast(user, skill, level, request);
}

LONEMS_SKILL_HANDLER(SkillId::kMechanic3AdvancedHomingBeacon) {
  LaunchHomingBeacon(user, skill, request);
}

LONEMS_SKILL_HANDLER(SkillId::kMechanic3RollOfTheDice) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  CastDice(user, skill, level,
           {.first = RollDiceFace(*field, skill.GetLevelData(level),
                                  DiceCount::kOne, 0)});
}

// Its psd half, ignoreMobpdpR, is a passive the PSD always holds
LONEMS_SKILL_HANDLER(SkillId::kMechanic3Overclock) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {MakeSkillTemporaryStat(
      stat::CharacterTemporaryStat::kIndieDamR,
      skill.GetLevelData(level).indie_dam_r(), skill, level, now)};
  user.SetTemporaryStat(entries);
}

}  // namespace lonems::game::skill
