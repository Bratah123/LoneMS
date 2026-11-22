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
LONEMS_SKILL_BUFF(SkillId::kJett3SlipstreamSuit,
                  {stat::CharacterTemporaryStat::kDEXR, wz::SkillField::kX},
                  {stat::CharacterTemporaryStat::kACCR, wz::SkillField::kY},
                  {stat::CharacterTemporaryStat::kIllusionStep,
                   wz::SkillField::kProp})

// A turret: its summon node has a move action, but it never walks
LONEMS_SUMMONED_TYPE(SkillId::kJett3TurretDeployment,
                     summoned::MoveAbility::kStop,
                     summoned::AssistType::kAttack);

}  // namespace lonems::game::skill
