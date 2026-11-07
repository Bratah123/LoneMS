#include "game/skill/explorer/explorer.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

LONEMS_SKILL_HANDLER(SkillId::kAranPolearmBooster) {
  ApplyWeaponBooster(user, skill, level);
}

}  // namespace lonems::game::skill
