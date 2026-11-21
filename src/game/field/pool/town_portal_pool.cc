#include "game/field/pool/town_portal_pool.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "game/constants/skill/skill_constants.h"
#include "game/field/field_state.h"
#include "game/field/pool/user_pool.h"
#include "net/packets/field/town_portal_packet.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::game::field {

void TownPortalPool::Create(const TownPortal& portal, const UserPool& users) {
  Remove(portal.owner_id, TownPortalRemoveType::kInstant, users);
  portals_.push_back(portal);
  users.Broadcast(net::packets::town_portal::TownPortalCreated(
      portal, TownPortalState::kCreated));
  util::LogDebug("[TownPortal] {} opened a door at ({}, {})", portal.owner_id,
                 portal.x, portal.y);
}

bool TownPortalPool::Remove(const uint32_t owner_id,
                            const TownPortalRemoveType remove,
                            const UserPool& users) {
  const auto found =
      std::ranges::find(portals_, owner_id, &TownPortal::owner_id);
  if (found == portals_.end()) {
    return false;
  }
  *found = portals_.back();
  portals_.pop_back();
  users.Broadcast(
      net::packets::town_portal::TownPortalRemoved(owner_id, remove));
  return true;
}

const TownPortal* TownPortalPool::Find(const uint32_t owner_id) const {
  const auto found =
      std::ranges::find(portals_, owner_id, &TownPortal::owner_id);
  return found != portals_.end() ? &*found : nullptr;
}

void TownPortalPool::SendEnterField(const user::User& user) const {
  for (const TownPortal& portal : portals_) {
    user.socket().SendPacket(net::packets::town_portal::TownPortalCreated(
        portal, TownPortalState::kStanding));
  }
}

void TownPortalPool::Update(const TownPortalClock::time_point now,
                            const UserPool& users) {
  for (size_t i = portals_.size(); i > 0; --i) {
    if (now >= portals_[i - 1].expires) {
      Remove(portals_[i - 1].owner_id, TownPortalRemoveType::kFade, users);
    }
  }
}

bool IsInTownPortalRect(const int32_t door_x, const int32_t door_y,
                        const FieldPoint point, const int32_t slack) {
  return std::abs(point.x - door_x) <=
             constants::kTownPortalHalfWidth + slack &&
         std::abs(point.y - door_y) <= constants::kTownPortalHalfHeight + slack;
}

}  // namespace lonems::game::field
