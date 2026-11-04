#include <array>

#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

// DoActiveSkill_StatChange flag 1: Haste's stats on the caster alone
LONEMS_SKILL_HANDLER(SkillId::kDual1SelfHaste) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kSpeed, data.speed(),
                             skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kJump, data.jump(),
                             skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

}  // namespace lonems::game::skill
