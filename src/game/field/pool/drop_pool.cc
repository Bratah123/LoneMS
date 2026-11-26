#include "game/field/pool/drop_pool.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include "game/constants/item/reward_constants.h"
#include "game/field/field_data.h"
#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "game/item/item_slot.h"
#include "net/packet.h"
#include "net/packets/field/drop_pool_packet.h"
#include "user/user.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

namespace {

void SendToViewers(const Drop& drop, const net::OutPacket& packet,
                   const UserPool& users) {
  if (drop.visible_count == 0) {
    users.Broadcast(packet);
    return;
  }
  users.FlushBroadcasts();
  for (const uint32_t character_id :
       std::span(drop.visible_to).first(drop.visible_count)) {
    if (const user::User* user = users.Find(character_id); user != nullptr) {
      user->socket().SendPacket(packet);
    }
  }
}

int32_t RemainingDelay(const Drop& drop, const DropClock::time_point now) {
  if (drop.IsShown(now)) {
    return 0;
  }
  return static_cast<int32_t>(
      std::chrono::ceil<std::chrono::milliseconds>(drop.created - now).count());
}

// The floor's y at x, truncated like GetFootholdUnderneath
int32_t FootholdYAt(const wz::StaticFoothold& foothold, const int32_t x) {
  const int64_t rise = int64_t{foothold.y2} - foothold.y1;
  const int64_t run = int64_t{foothold.x2} - foothold.x1;
  return static_cast<int32_t>(foothold.y1 + (rise * (x - foothold.x1)) / run);
}

bool IsWall(const wz::StaticFoothold& foothold) {
  return foothold.x1 == foothold.x2;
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
         own_type == DropOwnType::kExplosive ||
         now >= created + constants::kDropOwnershipTime;
}

bool Drop::CanPickUp(const uint32_t character_id,
                     const DropClock::time_point now) const {
  return pickable && IsVisibleTo(character_id) &&
         (owner_id == character_id || IsOwnershipOver(now));
}

bool Drop::IsSkillOwnedBy(const uint32_t character_id, const int32_t item,
                          const uint32_t source) const {
  return owner_id == character_id && source_id == source && item_id() == item;
}

DropPoint GetDropEndPointFromFoothold(const wz::FieldTemplate& field,
                                      const wz::StaticFoothold* start_foothold,
                                      const int32_t source_y,
                                      const int32_t target_x) {
  const wz::StaticFoothold* foothold = start_foothold;
  if (foothold == nullptr) {
    return {.x = static_cast<int16_t>(target_x),
            .y = static_cast<int16_t>(source_y)};
  }
  int32_t x = target_x;
  for (int32_t step = 0;; ++step) {
    const int32_t left = std::min(foothold->x1, foothold->x2);
    const int32_t right = std::max(foothold->x1, foothold->x2);
    if (x >= left && x <= right) {
      break;
    }
    const bool rightward = x > right;
    // The neighbour on the side of x: next continues from x2, prev from x1
    const int16_t neighbour_sn = rightward == (foothold->x2 > foothold->x1)
                                     ? foothold->next
                                     : foothold->prev;
    const wz::StaticFoothold* neighbour =
        neighbour_sn != 0 ? field.GetFoothold(neighbour_sn) : nullptr;
    if (neighbour == nullptr || IsWall(*neighbour) ||
        step == constants::kMaxDropFootholdSteps) {
      x = rightward
              ? std::max(left, right - constants::kDropPlatformEdgeMargin)
              : std::min(right, left + constants::kDropPlatformEdgeMargin);
      break;
    }
    foothold = neighbour;
  }
  return {.x = static_cast<int16_t>(x),
          .y = static_cast<int16_t>(FootholdYAt(*foothold, x))};
}

DropPoint GetDropEndPoint(const wz::FieldTemplate& field,
                          const FootholdIndex& footholds,
                          const int32_t source_x, const int32_t source_y,
                          const int32_t target_x) {
  const std::optional<FootholdPoint> floor = footholds.GetFootholdUnderneath(
      source_x, source_y - constants::kDropFloorSearchRise);
  const wz::StaticFoothold* foothold =
      floor ? field.GetFoothold(floor->foothold) : nullptr;
  return GetDropEndPointFromFoothold(field, foothold, source_y, target_x);
}

DropPoint GetDropEndPoint(const wz::FieldTemplate& field,
                          const int32_t source_x, const int32_t source_y,
                          const int32_t target_x) {
  const std::optional<FootholdPoint> floor = GetFootholdUnderneath(
      field, source_x, source_y - constants::kDropFloorSearchRise);
  const wz::StaticFoothold* foothold =
      floor ? field.GetFoothold(floor->foothold) : nullptr;
  return GetDropEndPointFromFoothold(field, foothold, source_y, target_x);
}

std::chrono::milliseconds GetMobDropDelay(
    const wz::MobTemplate& mob, const std::chrono::milliseconds hit_delay) {
  const std::chrono::milliseconds fade_start{
      std::max(mob.die1_fade_start(), 0)};
  return std::min(std::clamp(hit_delay, std::chrono::milliseconds::zero(),
                             constants::kMaxDropHitDelay) +
                      fade_start,
                  constants::kMaxMobDropDelay);
}

ObjectId DropPool::Spawn(Drop drop, const DropClock::time_point now,
                         const UserPool& users) {
  if (drops_.size() >= constants::kMaxDropsPerField) {
    const auto oldest =
        std::ranges::min_element(drops_.objects(), {}, &Drop::created);
    Remove(oldest->id, DropLeaveType::kByTimeOut, 0, users);
  }
  const ObjectId id = drops_.Insert(std::move(drop));
  Drop& stored = *drops_.Find(id);
  stored.id = id;
  next_expire_ = std::min(next_expire_, stored.expires);
  SendToViewers(stored,
                net::packets::drop_pool::DropEnterField(
                    stored,
                    stored.fading_out ? DropEnterType::kFadingOut
                                      : DropEnterType::kCreate,
                    RemainingDelay(stored, now)),
                users);
  return id;
}

void DropPool::Remove(const ObjectId id, const DropLeaveType type,
                      const uint32_t picker_id, const UserPool& users,
                      const uint32_t pet_index) {
  const Drop* drop = drops_.Find(id);
  if (drop == nullptr) {
    return;
  }
  SendToViewers(
      *drop,
      net::packets::drop_pool::DropLeaveField(id, type, picker_id, pet_index,
                                              std::chrono::milliseconds{0}),
      users);
  drops_.Erase(id);
}

void DropPool::Explode(const ObjectId id, const uint32_t picker_id,
                       const std::chrono::milliseconds delay,
                       const UserPool& users) {
  const Drop* drop = drops_.Find(id);
  if (drop == nullptr) {
    return;
  }
  SendToViewers(*drop,
                net::packets::drop_pool::DropLeaveField(
                    id, DropLeaveType::kExplode, picker_id, 0, delay),
                users);
  drops_.Erase(id);
}

size_t DropPool::CountSkillOwned(const uint32_t owner_id, const int32_t item_id,
                                 const uint32_t source_id) const {
  return static_cast<size_t>(
      std::ranges::count_if(drops_.objects(), [&](const Drop& drop) {
        return drop.IsSkillOwnedBy(owner_id, item_id, source_id);
      }));
}

std::optional<ObjectId> DropPool::FindOldestSkillOwned(
    const uint32_t owner_id, const int32_t item_id,
    const uint32_t source_id) const {
  const Drop* oldest = nullptr;
  for (const Drop& drop : drops_.objects()) {
    if (drop.IsSkillOwnedBy(owner_id, item_id, source_id) &&
        (oldest == nullptr || drop.created < oldest->created)) {
      oldest = &drop;
    }
  }
  return oldest == nullptr ? std::nullopt : std::optional(oldest->id);
}

void DropPool::SendEnterField(const user::User& user,
                              const DropClock::time_point now) const {
  for (const Drop& drop : drops_.objects()) {
    if (drop.fading_out || !drop.IsVisibleTo(user.character_id())) {
      continue;
    }
    // A shown drop enters landed, a flow restarts its fall from above
    const DropEnterType type = drop.IsShown(now) && !drop.is_flowing()
                                   ? DropEnterType::kOnTheFoothold
                                   : DropEnterType::kCreate;
    user.socket().SendPacket(net::packets::drop_pool::DropEnterField(
        drop, type, RemainingDelay(drop, now)));
  }
}

size_t DropPool::RemoveFlowing(const UserPool& users) {
  size_t removed = 0;
  // Erase moves the last drop into the hole, which this loop already checked
  for (size_t i = drops_.size(); i > 0; --i) {
    const Drop& drop = drops_.objects()[i - 1];
    if (drop.is_flowing()) {
      Remove(drop.id, DropLeaveType::kByTimeOut, 0, users);
      ++removed;
    }
  }
  return removed;
}

size_t DropPool::CountFlowing() const {
  return static_cast<size_t>(std::ranges::count_if(
      drops_.objects(), [](const Drop& drop) { return drop.is_flowing(); }));
}

void DropPool::Update(const DropClock::time_point now, const UserPool& users) {
  if (now < next_expire_) {
    return;
  }
  auto next_expire = DropClock::time_point::max();
  // Erase moves the last drop into the hole, which this loop already checked
  for (size_t i = drops_.size(); i > 0; --i) {
    const Drop& drop = drops_.objects()[i - 1];
    if (now >= drop.expires) {
      Remove(drop.id, DropLeaveType::kByTimeOut, 0, users);
    } else {
      next_expire = std::min(next_expire, drop.expires);
    }
  }
  next_expire_ = next_expire;
}

}  // namespace lonems::game::field
