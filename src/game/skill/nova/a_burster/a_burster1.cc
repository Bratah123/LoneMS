#include <array>

#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

LONEMS_SKILL_HANDLER(SkillId::kABurster1MelodyCross) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndieMHP,
                             data.indie_mhp(), skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndieBooster,
                             data.indie_booster(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

}  // namespace lonems::game::skill
