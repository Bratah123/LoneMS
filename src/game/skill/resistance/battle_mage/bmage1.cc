#include "game/skill/resistance/battle_mage/battle_mage.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/user.h"

namespace lonems::game::skill {

LONEMS_SKILL_HANDLER(SkillId::kBMageHastyAura) {
  CastBMageAura(user, skill, level);
}

}  // namespace lonems::game::skill
