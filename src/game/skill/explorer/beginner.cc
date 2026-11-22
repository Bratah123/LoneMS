#include <span>

#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

// Regen n is the HP UserBuffs::HealRegen heals every kRegenHealInterval
LONEMS_SKILL_BUFF(SkillId::kNoviceRecovery,
                  {stat::CharacterTemporaryStat::kRegen, wz::SkillField::kX})

}  // namespace lonems::game::skill
