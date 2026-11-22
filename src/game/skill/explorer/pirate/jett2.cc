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
LONEMS_SKILL_BUFF(SkillId::kJett2BountyChaser,
                  {stat::CharacterTemporaryStat::kIndieCr,
                   wz::SkillField::kIndieCr},
                  {stat::CharacterTemporaryStat::kIndieDamR,
                   wz::SkillField::kIndieDamR})

}  // namespace lonems::game::skill
