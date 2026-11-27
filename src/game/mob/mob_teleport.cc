#include "game/mob/mob_teleport.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <span>
#include <utility>

#include "game/constants/mob/mob_constants.h"
#include "util/rng.h"
#include "wz/field_info.h"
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

[[nodiscard]] int64_t MobTeleportPointDistance(
    const wz::MobTeleportPoint& point, const int32_t mob_x,
    const int32_t mob_y) {
  const int64_t dx = int64_t{point.x} - mob_x;
  const int64_t dy = int64_t{point.y} - mob_y;
  return (dx * dx) + (dy * dy);
}

}  // namespace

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

bool IsMobTeleportFieldPointType(const uint32_t type) {
  return type == kMobTeleportToPoint || type == kMobTeleportFirstNumberedPoint;
}

bool IsMobTeleportIndexedPointType(const uint32_t type) {
  return type == kMobTeleportToScriptedPoint;
}

bool IsMobTeleportLevelUsable(const wz::MobSkillLevelData& data) {
  if (data.x <= 0) {
    return false;
  }
  const auto type = static_cast<uint32_t>(data.x);
  if (type == kMobTeleportAwayFromNearerEdge) {
    return data.y > 0;
  }
  if (IsMobTeleportIndexedPointType(type)) {
    return data.y >= 0 && std::cmp_less(data.y, wz::kMaxMobTeleportPoints);
  }
  return IsMobTeleportToUserType(type) || IsMobTeleportFieldPointType(type);
}

std::optional<wz::MobTeleportPoint> PickMobTeleportPoint(
    const std::span<const wz::MobTeleportPoint> points, const int32_t mob_x,
    const int32_t mob_y, util::Rng* rng) {
  const std::span<const wz::MobTeleportPoint> usable =
      points.first(std::min(points.size(), wz::kMaxMobTeleportPoints));
  if (usable.empty()) {
    return std::nullopt;
  }
  if (usable.size() == 1) {
    return usable.front();
  }
  const auto nearest = std::ranges::min_element(
      usable, {}, [&](const wz::MobTeleportPoint& point) {
        return MobTeleportPointDistance(point, mob_x, mob_y);
      });
  const auto nearest_index = static_cast<size_t>(nearest - usable.begin());
  constexpr int64_t kMinStepSquared =
      int64_t{constants::kMinMobTeleportStep} * constants::kMinMobTeleportStep;
  std::array<size_t, wz::kMaxMobTeleportPoints> far_points{};
  size_t far_count = 0;
  std::array<size_t, wz::kMaxMobTeleportPoints> other{};
  size_t other_count = 0;
  for (size_t index = 0; index < usable.size(); ++index) {
    if (index == nearest_index) {
      continue;
    }
    other[other_count++] = index;
    if (MobTeleportPointDistance(usable[index], mob_x, mob_y) >=
        kMinStepSquared) {
      far_points[far_count++] = index;
    }
  }
  const std::span<const size_t> pool =
      far_count > 0 ? std::span(far_points).first(far_count)
                    : std::span(other).first(other_count);
  const size_t pick = pool.size() == 1 || rng == nullptr
                          ? 0
                          : static_cast<size_t>(rng->NextInt(
                                0, static_cast<int32_t>(pool.size()) - 1));
  return usable[pool[pick]];
}

std::optional<wz::MobTeleportPoint> FindIndexedMobTeleportPoint(
    const std::span<const wz::MobTeleportPoint> points, const int32_t index) {
  if (index < 0 || !std::cmp_less(index, points.size())) {
    return std::nullopt;
  }
  const wz::MobTeleportPoint& point = points[static_cast<size_t>(index)];
  if (!std::in_range<int16_t>(point.x) || !std::in_range<int16_t>(point.y)) {
    return std::nullopt;
  }
  return point;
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
    const wz::MobSkillLevelData& data, const int32_t mob_x, const int32_t mob_y,
    const MobTeleportBounds& bounds) {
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

}  // namespace lonems::game::mob
