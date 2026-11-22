#include <array>

#include "game/constants/skill/skill_constants.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

LONEMS_SKILL_HANDLER(SkillId::kWindBreaker2BowBooster1023) {
  ApplyWeaponBooster(user, skill, level);
}

// Its text: Weapon ATT indiePad, Critical Rate x, no arrows spent
LONEMS_SKILL_BUFF(
    SkillId::kWindBreaker2SylvanAid,
    {stat::CharacterTemporaryStat::kIndiePAD, wz::SkillField::kIndiePad},
    {stat::CharacterTemporaryStat::kCriticalBuff, wz::SkillField::kX},
    {stat::CharacterTemporaryStat::kSoulArrow, constants::kSoulArrowActive})

}  // namespace lonems::game::skill
