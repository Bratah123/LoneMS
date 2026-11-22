#include <array>
#include <optional>
#include <string_view>

#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/resistance/mechanic/mechanic.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

LONEMS_SKILL_HANDLER(SkillId::kMechanic2MechanicRage) {
  ApplyWeaponBooster(user, skill, level);
}

// is_powerguard_applied 0xCDFF80 reflects by Guard n while on the mech
LONEMS_SKILL_HANDLER(SkillId::kMechanic2PerfectArmor) {
  if (ToggleOffBuff(user, skill.skill_id())) {
    return;
  }
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array entries = {
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kGuard,
                             skill.GetLevelData(level).x(), skill, level, now)};
  HoldUntilToggledOff(entries[0], now);
  user.buffs().SetTemporaryStat(entries);
}

LONEMS_SKILL_USE_GATE(SkillId::kMechanic2HomingBeacon) {
  return CheckHomingBeaconCast(user, skill, level, request);
}

LONEMS_SKILL_HANDLER(SkillId::kMechanic2HomingBeacon) {
  LaunchHomingBeacon(user, skill, request);
}

}  // namespace lonems::game::skill
