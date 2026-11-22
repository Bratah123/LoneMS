#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <optional>
#include <string_view>

#include "game/constants/field/open_gate_constants.h"
#include "game/field/field.h"
#include "game/field/field_state.h"
#include "game/field/pool/open_gate_pool.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/summoned/summoned.h"
#include "user/social/user_party.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// DoActiveSkill_OpenGate 0x153B183: CField+860 bit 0x2 refuses the cast
constexpr int32_t kNoOpenGateFieldLimit = 0x2;
// CPortalList::FindPortal 0xBD6310 skips Map.wz pt 0, the start points
constexpr int32_t kOpenGateStartPointPortalType = 0;

// CPortalList::FindPortal 0xBD6310: PtInRect, right and bottom exclusive
[[nodiscard]] bool IsOpenGateNearPortal(const wz::FieldTemplate& map,
                                        const field::FieldPoint point) {
  return std::ranges::any_of(map.portals(), [&](const wz::Portal& portal) {
    const int32_t dx = point.x - portal.x;
    const int32_t dy = point.y - portal.y;
    return portal.type != kOpenGateStartPointPortalType &&
           dx >= -constants::kOpenGatePortalClearance &&
           dx < constants::kOpenGatePortalClearance &&
           dy >= -constants::kOpenGatePortalHalfHeight &&
           dy < constants::kOpenGatePortalHalfHeight;
  });
}

[[nodiscard]] bool IsOpenGateNearUser(const user::User& user,
                                      const field::FieldPoint point) {
  return std::abs(point.x - user.position().x) <=
             constants::kOpenGateTankForward + constants::kOpenGateCastSlack &&
         std::abs(point.y - user.position().y) <=
             constants::kOpenGateFootholdSnap + constants::kOpenGateCastSlack;
}

[[nodiscard]] bool IsWithinOpenGateDistance(const field::OpenGate& gate,
                                            const field::FieldPoint point) {
  const int64_t dx = int64_t{point.x} - gate.x;
  const int64_t dy = int64_t{point.y} - gate.y;
  const int64_t reach = constants::kMaxOpenGateDistance;
  return dx * dx + dy * dy <= reach * reach;
}

// The slot a new gate takes: the free one, else the older gate's
[[nodiscard]] std::expected<field::OpenGateSlot, std::string_view>
PlanOpenGateSlot(const field::OpenGatePool& pool, const uint32_t owner_id,
                 const field::FieldPoint point) {
  const field::OpenGatePair pair = pool.FindPair(owner_id);
  field::OpenGateSlot slot = field::OpenGateSlot::kGate1;
  const field::OpenGate* staying = nullptr;
  if (pair.gate1 == nullptr) {
    staying = pair.gate2;
  } else if (pair.gate2 == nullptr) {
    slot = field::OpenGateSlot::kGate2;
    staying = pair.gate1;
  } else {
    const bool gate1_older = pair.gate1->created <= pair.gate2->created;
    slot =
        gate1_older ? field::OpenGateSlot::kGate1 : field::OpenGateSlot::kGate2;
    staying = gate1_older ? pair.gate2 : pair.gate1;
  }
  if (staying != nullptr && !IsWithinOpenGateDistance(*staying, point)) {
    return std::unexpected(std::string_view("too far from the other gate"));
  }
  if (!pool.CanCreate(owner_id, slot)) {
    return std::unexpected(std::string_view("the field holds the most gates"));
  }
  return slot;
}

}  // namespace

LONEMS_SKILL_USE_GATE(SkillId::kMechanic2OpenPortalGx9) {
  const field::Field* field = user.field();
  if (field == nullptr || !request.point) {
    return std::string_view("no field or no cast point");
  }
  const wz::FieldTemplate& map = field->field_template();
  if ((map.field_limit() & kNoOpenGateFieldLimit) != 0) {
    return std::string_view("the field forbids Open Gate");
  }
  if (!IsOpenGateNearUser(user, *request.point)) {
    return std::string_view("the cast point is far from the user");
  }
  // DoActiveSkill_OpenGate 0x153B1E9 looks for portals around the user
  if (IsOpenGateNearPortal(map, field::FieldPoint{.x = user.position().x,
                                                  .y = user.position().y})) {
    return std::string_view("a portal is near the user");
  }
  const std::expected<field::OpenGateSlot, std::string_view> slot =
      PlanOpenGateSlot(field->open_gate_pool(), user.character_id(),
                       *request.point);
  if (!slot) {
    return slot.error();
  }
  return std::nullopt;
}

// Each gate lasts time s from its own cast, with Robot Mastery's y percent
LONEMS_SKILL_HANDLER(SkillId::kMechanic2OpenPortalGx9) {
  field::Field* field = user.field();
  if (field == nullptr || !request.point) {
    return;
  }
  const std::expected<field::OpenGateSlot, std::string_view> slot =
      PlanOpenGateSlot(field->open_gate_pool(), user.character_id(),
                       *request.point);
  if (!slot) {
    util::LogWarn("[Skill] {} Open Gate not placed: {}", user.character_id(),
                  slot.error());
    return;
  }
  const field::OpenGateClock::time_point now = field::OpenGateClock::now();
  const field::OpenGate gate{.owner_id = user.character_id(),
                             .slot = *slot,
                             .x = static_cast<int16_t>(request.point->x),
                             .y = static_cast<int16_t>(request.point->y),
                             .party_id = user.party().party_members().party_id,
                             .created = now,
                             .expires = now + summoned::GetSummonedDuration(
                                                  user.character_data(), skill,
                                                  static_cast<uint8_t>(level))};
  field->open_gate_pool().Create(gate, field->user_pool());
}

}  // namespace lonems::game::skill
