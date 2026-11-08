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

// DoActiveSkill_WeaponBooster 0x15521C6 for the desperado, weapon type 23
LONEMS_SKILL_HANDLER(SkillId::kDAvenger2BattlePact) {
  ApplyWeaponBooster(user, skill, level);
}

// Its text: Weapon ATT +indiePad
LONEMS_SKILL_HANDLER(SkillId::kDAvenger2AbyssalConnection) {
  const stat::TemporaryStatEntry attack =
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndiePAD,
                             skill.GetLevelData(level).indie_pad(), skill,
                             level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&attack, 1));
}

}  // namespace lonems::game::skill
