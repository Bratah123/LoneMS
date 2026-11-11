#include <array>

#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

// GetAddEvasionBySkill 0xD081C0 reads IllusionStep's prop for this reason
LONEMS_SKILL_HANDLER(SkillId::kJett3SlipstreamSuit) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kDEXR, data.x(),
                             skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kACCR, data.y(),
                             skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIllusionStep,
                             data.prop(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

// A turret: its summon node has a move action, but it never walks
LONEMS_SUMMONED_TYPE(SkillId::kJett3TurretDeployment,
                     summoned::MoveAbility::kStop,
                     summoned::AssistType::kAttack);

}  // namespace lonems::game::skill
