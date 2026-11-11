#include <array>

#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

// Its strX / dexX are passive (psd 1), the indie stats are the buff
LONEMS_SKILL_HANDLER(SkillId::kJett2BountyChaser) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndieCr,
                             data.indie_cr(), skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndieDamR,
                             data.indie_dam_r(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

}  // namespace lonems::game::skill
