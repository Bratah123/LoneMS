#include <array>

#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

// DoActiveSkill_StatChange 0x154736D refuses it while nSneak is above 0
LONEMS_SKILL_BUFF(SkillId::kCitizenInfiltrate,
                  {stat::CharacterTemporaryStat::kSneak, wz::SkillField::kX},
                  {stat::CharacterTemporaryStat::kSpeed,
                   wz::SkillField::kSpeed})

}  // namespace lonems::game::skill
