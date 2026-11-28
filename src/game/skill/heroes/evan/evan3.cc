#include "game/skill/explorer/magician/magician.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"

namespace lonems::game::skill {

LONEMS_SKILL_HANDLER(SkillId::kEvan3MagicGuard) {
  ApplyMagicGuard(user, skill, level);
}

}  // namespace lonems::game::skill
