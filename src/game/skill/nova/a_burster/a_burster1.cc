#include <array>

#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

LONEMS_SKILL_BUFF(SkillId::kABurster1MelodyCross,
                  {stat::CharacterTemporaryStat::kIndieMHP,
                   wz::SkillField::kIndieMhp},
                  {stat::CharacterTemporaryStat::kIndieBooster,
                   wz::SkillField::kIndieBooster})

}  // namespace lonems::game::skill
