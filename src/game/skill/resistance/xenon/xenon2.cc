#include <array>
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

// CalcDamage adds CriticalBuff n to the critical rate. powerCon needs a handler
LONEMS_SKILL_BUFF(SkillId::kResHybrid2PerspectiveShift,
                  {stat::CharacterTemporaryStat::kCriticalBuff,
                   wz::SkillField::kX})

LONEMS_SKILL_BUFF(SkillId::kResHybrid2EfficiencyStreamline,
                  {stat::CharacterTemporaryStat::kIndieMHPR,
                   wz::SkillField::kIndieMhpR},
                  {stat::CharacterTemporaryStat::kIndieMMPR,
                   wz::SkillField::kIndieMmpR})

// DoActiveSkill_WeaponBooster checks weapon 24, the Whip Blade
LONEMS_SKILL_HANDLER(SkillId::kResHybrid2XenonBooster) {
  ApplyWeaponBooster(user, skill, level);
}

}  // namespace lonems::game::skill
