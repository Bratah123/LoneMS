#include "game/skill/explorer/explorer.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"

namespace lonems::game::skill {

LONEMS_SKILL_HANDLER(SkillId::kNightWalker2ThrowingBooster) {
  ApplyWeaponBooster(user, skill, level);
}

}  // namespace lonems::game::skill
