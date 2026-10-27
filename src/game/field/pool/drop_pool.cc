#include "game/field/pool/drop_pool.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

#include "game/constants/reward_constants.h"
#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "game/item/item_slot.h"
#include "net/packet.h"
#include "net/packets/field/drop_pool_packet.h"
#include "user/user.h"

namespace lonems::game::field {

namespace {

// A drop the client already shows needs no fall delay
constexpr int32_t kNoEnterDelay = 0;

void SendToViewers(const Drop& drop, const net::OutPacket& packet,
                   const UserPool& users) {
  if (drop.visible_count == 0) {
    users.Broadcast(packet);
    return;
  }
  for (const uint32_t character_id :
       std::span(drop.visible_to).first(drop.visible_count)) {
    if (const user::User* user = users.Find(character_id); user != nullptr) {
      user->socket().SendPacket(packet);
    }
  }
}

}  // namespace

int32_t Drop::item_id() const { return item ? item::Base(*item).item_id : 0; }

int32_t Drop::info() const { return item ? item_id() : meso; }

bool Drop::IsVisibleTo(const uint32_t character_id) const {
  if (visible_count == 0) {
    return true;
  }
  return std::ranges::contains(std::span(visible_to).first(visible_count),
                               character_id);
}

bool Drop::IsOwnershipOver(const DropClock::time_point now) const {
  return owner_id == 0 || own_type == DropOwnType::kFreeForAll ||
         now >= created + constants::kDropOwnershipTime;
}

bool Drop::CanPickUp(const uint32_t character_id,
                     const DropClock::time_point now) const {
  return IsVisibleTo(character_id) &&
         (owner_id == character_id || IsOwnershipOver(now));
}

ObjectId DropPool::Spawn(Drop drop, const std::chrono::milliseconds delay,
                         const UserPool& users) {
  if (drops_.size() >= constants::kMaxDropsPerField) {
    const auto oldest =
        std::ranges::min_element(drops_.objects(), {}, &Drop::created);
    Remove(oldest->id, DropLeaveType::kByTimeOut, 0, users);
  }
  const ObjectId id = drops_.Insert(std::move(drop));
  Drop& stored = *drops_.Find(id);
  stored.id = id;
  SendToViewers(
      stored,
      net::packets::drop_pool::DropEnterField(
          stored, DropEnterType::kCreate, static_cast<int32_t>(delay.count())),
      users);
  return id;
}

void DropPool::Remove(const ObjectId id, const DropLeaveType type,
                      const uint32_t picker_id, const UserPool& users) {
  const Drop* drop = drops_.Find(id);
  if (drop == nullptr) {
    return;
  }
  SendToViewers(*drop,
                net::packets::drop_pool::DropLeaveField(id, type, picker_id),
                users);
  drops_.Erase(id);
}

void DropPool::SendEnterField(const user::User& user) const {
  for (const Drop& drop : drops_.objects()) {
    if (drop.IsVisibleTo(user.character_id())) {
      user.socket().SendPacket(net::packets::drop_pool::DropEnterField(
          drop, DropEnterType::kJustShowing, kNoEnterDelay));
    }
  }
}

void DropPool::Update(const DropClock::time_point now, const UserPool& users) {
  // Erase moves the last drop into the hole, which this loop already checked
  for (size_t i = drops_.size(); i > 0; --i) {
    const Drop& drop = drops_.objects()[i - 1];
    if (now >= drop.expires) {
      Remove(drop.id, DropLeaveType::kByTimeOut, 0, users);
    }
  }
}

}  // namespace lonems::game::field
