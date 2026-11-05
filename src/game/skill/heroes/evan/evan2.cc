#include "game/skill/explorer/magician/magician.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

LONEMS_SKILL_HANDLER(SkillId::kEvan2Teleport) {
  OpenTeleportWindow(user, skill.skill_id());
}

LONEMS_SKILL_EVENT(SkillId::kEvan2Teleport, SkillEvent::kFieldTick) {
  ExpireTeleportWindow(user, skill.skill_id());
}

}  // namespace lonems::game::skill
