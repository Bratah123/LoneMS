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
LONEMS_SKILL_BUFF(SkillId::kDual1SelfHaste,
                  {stat::CharacterTemporaryStat::kSpeed,
                   wz::SkillField::kSpeed},
                  {stat::CharacterTemporaryStat::kJump, wz::SkillField::kJump})

}  // namespace lonems::game::skill
