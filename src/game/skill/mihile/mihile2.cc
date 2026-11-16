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

LONEMS_SKILL_HANDLER(SkillId::kMichael2SwordBooster) {
  ApplyWeaponBooster(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kMichael2Rage) {
  const stat::TemporaryStatEntry rage =
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndiePAD,
                             skill.GetLevelData(level).indie_pad(), skill,
                             level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&rage, 1));
}

}  // namespace lonems::game::skill
