#include "game/skill/explorer/explorer.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

// DoActiveSkill_CombatStep 0x1540470 dashes on its own and sends only the cost
LONEMS_SKILL_HANDLER(SkillId::kAranCombatStep) {}

LONEMS_SKILL_HANDLER(SkillId::kAranPolearmBooster) {
  ApplyWeaponBooster(user, skill, level);
}

}  // namespace lonems::game::skill
