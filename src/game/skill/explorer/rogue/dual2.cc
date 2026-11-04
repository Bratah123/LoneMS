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

LONEMS_SKILL_HANDLER(SkillId::kDual2ChannelKarma) {
  const stat::TemporaryStatEntry karma =
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndiePAD,
                             skill.GetLevelData(level).indie_pad(), skill,
                             level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&karma, 1));
}

// DoActiveSkill_WeaponBooster 0x1546EE0 sends it only with dagger and katara
LONEMS_SKILL_HANDLER(SkillId::kDual2KataraBooster) {
  ApplyWeaponBooster(user, skill, level);
}

}  // namespace lonems::game::skill
