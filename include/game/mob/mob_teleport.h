#ifndef LONEMS_GAME_MOB_MOB_TELEPORT_H_
#define LONEMS_GAME_MOB_MOB_TELEPORT_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "util/rng.h"
#include "wz/field_info.h"
#include "wz/skill_info.h"

namespace lonems::game::mob {

using MobTeleportClock = std::chrono::steady_clock;

inline constexpr uint32_t kMobTeleportToReceivingUser = 1;
inline constexpr uint32_t kMobTeleportToReceivingUserAlternate = 2;
inline constexpr uint32_t kMobTeleportToPoint = 3;
inline constexpr uint32_t kMobTeleportAwayFromNearerEdge = 4;
inline constexpr uint32_t kMobTeleportFirstNumberedPoint = 5;
inline constexpr uint32_t kMobTeleportLastNumberedPoint = 9;
inline constexpr uint32_t kMobTeleportToScriptedPoint = 100;

[[nodiscard]] bool IsMobTeleportToUserType(uint32_t type);
[[nodiscard]] bool IsMobTeleportToPointType(uint32_t type);
[[nodiscard]] bool IsMobTeleportFieldPointType(uint32_t type);
[[nodiscard]] bool IsMobTeleportIndexedPointType(uint32_t type);
[[nodiscard]] bool IsMobTeleportLevelUsable(const wz::MobSkillLevelData& data);

struct MobTeleportBounds {
  int32_t left = 0;
  int32_t right = 0;
};

struct MobTeleportRequest {
  uint32_t type = 0;
  int32_t distance = 0;
  int32_t x = 0;
  int32_t y = 0;
  std::optional<int32_t> server_x;
  std::optional<int32_t> server_y;

  [[nodiscard]] static std::optional<MobTeleportRequest> FromSkillLevel(
      const wz::MobSkillLevelData& data, int32_t mob_x, int32_t mob_y,
      const MobTeleportBounds& bounds);

  [[nodiscard]] bool moves_to_receiving_user() const {
    return IsMobTeleportToUserType(type);
  }
};

[[nodiscard]] int32_t MobTeleportAwayFromNearerEdge(
    int32_t mob_x, int32_t distance, const MobTeleportBounds& bounds);

[[nodiscard]] std::optional<wz::MobTeleportPoint> PickMobTeleportPoint(
    std::span<const wz::MobTeleportPoint> points, int32_t mob_x, int32_t mob_y,
    util::Rng* rng);
[[nodiscard]] std::optional<wz::MobTeleportPoint> FindIndexedMobTeleportPoint(
    std::span<const wz::MobTeleportPoint> points, int32_t index);

inline constexpr size_t kMaxPendingMobTeleports = 16;

struct PendingMobTeleport {
  uint32_t mob_id = 0;
  int32_t skill = 0;
  int32_t level = 0;
  MobTeleportClock::time_point due;
  uint32_t target_character = 0;
};

class MobTeleportQueue {
 public:
  bool Schedule(const PendingMobTeleport& pending);
  void Forget(uint32_t mob_id);
  size_t TakeDue(MobTeleportClock::time_point now,
                 std::span<PendingMobTeleport, kMaxPendingMobTeleports> out);
  [[nodiscard]] bool empty() const { return count_ == 0; }

 private:
  std::array<PendingMobTeleport, kMaxPendingMobTeleports> pending_{};
  size_t count_ = 0;
};

}  // namespace lonems::game::mob

#endif
