#include <array>
#include <span>

#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

// Booster n is the attack speed change, a negative x is faster
LONEMS_SKILL_HANDLER(SkillId::kSpearmanWeaponBooster) {
  const stat::TemporaryStatEntry booster = MakeSkillTemporaryStat(
      stat::CharacterTemporaryStat::kBooster, skill.GetLevelData(level).x(),
      skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&booster, 1));
}

// MaxHP and MaxMP n are the percent BasicStat::SetFrom 0xD22540 adds
LONEMS_SKILL_HANDLER(SkillId::kSpearmanHyperBody) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array stats = {
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kMaxHP, data.x(),
                             skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kMaxMP, data.y(),
                             skill, level, now),
  };
  user.SetTemporaryStat(stats);
}

}  // namespace lonems::game::skill
