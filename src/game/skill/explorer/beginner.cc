#include <span>

#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

// Regen n is the HP User::HealRegen heals every kRegenHealInterval
LONEMS_SKILL_HANDLER(SkillId::kNoviceRecovery) {
  const stat::TemporaryStatEntry regen = MakeSkillTemporaryStat(
      stat::CharacterTemporaryStat::kRegen, skill.GetLevelData(level).x(),
      skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&regen, 1));
}

}  // namespace lonems::game::skill
