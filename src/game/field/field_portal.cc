#include <cstdint>
#include <cstdlib>
#include <string_view>

#include "game/field/field.h"
#include "game/field/field_state.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"

namespace lonems::game::field {

namespace {

// CPortalList::FindPortal (KMST 0xE52ED0) takes y within 50 of the portal
constexpr int32_t kPortalRangeY = 50;
// The widest x range HandleUpKeyDown 0x14DA37A passes to FindPortal
constexpr int32_t kPortalRangeX = 200;

bool IsNearPortal(const int32_t x, const int32_t y, const wz::Portal& portal) {
  return std::abs(x - portal.x) <= kPortalRangeX &&
         std::abs(y - portal.y) <= kPortalRangeY;
}

}  // namespace

bool Field::OnUserPortalTeleport(user::User& user,
                                 const PortalTeleportRequest& request) {
  const wz::Portal* portal =
      field_template_->GetPortalByName(request.portal_name);
  const wz::Portal* target =
      portal == nullptr ? nullptr
                        : field_template_->GetPortalByName(portal->target_name);
  const user::FieldPosition& known = user.position();
  const char* refusal = nullptr;
  if (request.field_key != user.field_key()) {
    refusal = "stale field key";
  } else if (portal == nullptr) {
    refusal = "no such portal";
  } else if (portal->target_field != field_id() || target == nullptr) {
    refusal = "portal does not lead into this field";
  } else if (request.target_position.x != target->x ||
             request.target_position.y != target->y) {
    refusal = "target position is not the target portal";
  } else if (!IsNearPortal(request.position.x, request.position.y, *portal) ||
             !IsNearPortal(known.x, known.y, *portal)) {
    refusal = "user is not at the portal";
  }
  if (refusal != nullptr) {
    util::LogWarn(
        "[Field {}] Refused portal teleport of character {} through '{}' at "
        "({}, {}), server position ({}, {}): {}.",
        field_id(), user.character_id(), request.portal_name,
        request.position.x, request.position.y, known.x, known.y, refusal);
    return false;
  }
  user.OnMove(user::FieldPosition{.x = static_cast<int16_t>(target->x),
                                  .y = static_cast<int16_t>(target->y),
                                  .foothold = 0,
                                  .move_action = known.move_action});
  return true;
}

}  // namespace lonems::game::field
