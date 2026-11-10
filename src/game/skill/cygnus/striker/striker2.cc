#include "game/skill/explorer/explorer.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

// DoActiveSkill_WeaponBooster 0x155126D with weapon type 48, the knuckle
LONEMS_SKILL_HANDLER(SkillId::kStriker2KnuckleBooster1022) {
  ApplyWeaponBooster(user, skill, level);
}

}  // namespace lonems::game::skill
