#include "game/mob/mob_teleport.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <span>

#include "wz/skill_info.h"

namespace lonems::game::mob {

namespace {

[[nodiscard]] int32_t ClampMobTeleportX(const int32_t x,
                                        const MobTeleportBounds& bounds) {
  if (bounds.left > bounds.right) {
    return x;
  }
  return std::clamp(x, bounds.left, bounds.right);
}

}

bool IsMobTeleportToUserType(const uint32_t type) {
  return type == kMobTeleportToReceivingUser ||
         type == kMobTeleportToReceivingUserAlternate;
}

bool IsMobTeleportToPointType(const uint32_t type) {
  return type == kMobTeleportToPoint ||
         (type >= kMobTeleportFirstNumberedPoint &&
          type <= kMobTeleportLastNumberedPoint) ||
         type == kMobTeleportToScriptedPoint;
}

bool IsMobTeleportLevelUsable(const wz::MobSkillLevelData& data) {
  if (data.x <= 0) {
    return false;
  }
  const auto type = static_cast<uint32_t>(data.x);
  if (type == kMobTeleportAwayFromNearerEdge) {
    return data.y > 0;
  }
  return IsMobTeleportToUserType(type);
}

int32_t MobTeleportAwayFromNearerEdge(const int32_t mob_x,
                                      const int32_t distance,
                                      const MobTeleportBounds& bounds) {
  const int64_t to_left = std::llabs(int64_t{bounds.left} - mob_x);
  const int64_t to_right = std::llabs(int64_t{bounds.right} - mob_x);
  const int64_t moved = to_left <= to_right ? int64_t{mob_x} + distance
                                            : int64_t{mob_x} - distance;
  const int64_t in_range =
      std::clamp<int64_t>(moved, std::numeric_limits<int32_t>::min(),
                          std::numeric_limits<int32_t>::max());
  return ClampMobTeleportX(static_cast<int32_t>(in_range), bounds);
}

std::optional<MobTeleportRequest> MobTeleportRequest::FromSkillLevel(
    const wz::MobSkillLevelData& data, const int32_t mob_x,
    const int32_t mob_y, const MobTeleportBounds& bounds) {
  if (!IsMobTeleportLevelUsable(data)) {
    return std::nullopt;
  }
  MobTeleportRequest request;
  request.type = static_cast<uint32_t>(data.x);
  if (request.type == kMobTeleportAwayFromNearerEdge) {
    request.distance = data.y;
    request.server_x = MobTeleportAwayFromNearerEdge(mob_x, data.y, bounds);
    request.server_y = mob_y;
  }
  return request;
}

bool MobTeleportQueue::Schedule(const PendingMobTeleport& pending) {
  const std::span<PendingMobTeleport> live = std::span(pending_).first(count_);
  if (const auto found =
          std::ranges::find(live, pending.mob_id, &PendingMobTeleport::mob_id);
      found != live.end()) {
    *found = pending;
    return true;
  }
  if (count_ == pending_.size()) {
    return false;
  }
  pending_[count_++] = pending;
  return true;
}

void MobTeleportQueue::Forget(const uint32_t mob_id) {
  for (size_t i = count_; i > 0; --i) {
    if (pending_[i - 1].mob_id == mob_id) {
      pending_[i - 1] = pending_[--count_];
    }
  }
}

size_t MobTeleportQueue::TakeDue(
    const MobTeleportClock::time_point now,
    const std::span<PendingMobTeleport, kMaxPendingMobTeleports> out) {
  size_t taken = 0;
  for (size_t i = count_; i > 0; --i) {
    if (pending_[i - 1].due <= now) {
      out[taken++] = pending_[i - 1];
      pending_[i - 1] = pending_[--count_];
    }
  }
  return taken;
}

}
