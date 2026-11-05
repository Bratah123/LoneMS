#include <cstdint>
#include <optional>
#include <string_view>

#include "account/account.h"
#include "game/field/field.h"
#include "game/skill/explorer/magician/magician.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/user.h"
#include "wz/field_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// TryRegisterTeleport 0x14D41E4 refuses a non-admin on these fieldLimit bits
constexpr int32_t kDragonBlinkFieldLimit = 0x1 | 0x2 | 0x20000 | 0x800000;

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kEvan6MagicBooster) {
  ApplyMagicBooster(user, skill, level);
}

LONEMS_SKILL_USE_GATE(SkillId::kEvan6DragonBlink) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return std::string_view("no field");
  }
  if (!user.account().IsAdminAccount() &&
      (field->field_template().field_limit() & kDragonBlinkFieldLimit) != 0) {
    return std::string_view("the field forbids Dragon Blink");
  }
  return std::nullopt;
}

// The client picked a random foothold and moves there by CP UserMove
LONEMS_SKILL_HANDLER(SkillId::kEvan6DragonBlink) {
  SkillEventData teleported;
  teleported.teleported = {.skill_id = skill.skill_id(),
                           .from_x = user.position().x,
                           .from_y = user.position().y};
  RunSkillEvents(user, SkillEvent::kTeleported, teleported);
}

}  // namespace lonems::game::skill
