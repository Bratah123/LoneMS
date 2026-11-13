#include <array>
#include <span>

#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

// CalcDamage adds CriticalBuff n to the critical rate. powerCon needs a handler
LONEMS_SKILL_HANDLER(SkillId::kResHybrid2PerspectiveShift) {
  const stat::TemporaryStatEntry shift =
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kCriticalBuff,
                             skill.GetLevelData(level).x(), skill, level,
                             stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&shift, 1));
}

LONEMS_SKILL_HANDLER(SkillId::kResHybrid2EfficiencyStreamline) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndieMHPR,
                             data.indie_mhp_r(), skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndieMMPR,
                             data.indie_mmp_r(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

// DoActiveSkill_WeaponBooster checks weapon 24, the Whip Blade
LONEMS_SKILL_HANDLER(SkillId::kResHybrid2XenonBooster) {
  ApplyWeaponBooster(user, skill, level);
}

}  // namespace lonems::game::skill
