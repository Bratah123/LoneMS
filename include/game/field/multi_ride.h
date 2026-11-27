#ifndef LONEMS_GAME_FIELD_MULTI_RIDE_H_
#define LONEMS_GAME_FIELD_MULTI_RIDE_H_

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>

#include "world/party/party.h"

namespace lonems::game::field {

inline constexpr size_t kMaxMultiRideSeats = world::party::kMaxPartyMembers - 1;
inline constexpr uint32_t kEmptyMultiRideSeat = 0;
// MultiRideState_Decode 0x1614B30 reads zero for a user riding alone
inline constexpr uint32_t kNoMultiRideDriver = 0;
inline constexpr int32_t kNoMultiRideVehicle = 0;

struct MultiRideDriver {
  int32_t vehicle_item_id = 0;
  std::array<uint32_t, kMaxMultiRideSeats> passengers{};

  [[nodiscard]] size_t passenger_count() const {
    return kMaxMultiRideSeats - static_cast<size_t>(std::ranges::count(
                                    passengers, kEmptyMultiRideSeat));
  }
};

struct MultiRidePassenger {
  uint32_t driver_id = 0;
  int32_t seat = 0;
};

struct MultiRideInvite {
  uint32_t driver_id = 0;
  int32_t vehicle_item_id = 0;
  std::chrono::steady_clock::time_point expires;
};

using MultiRideRole =
    std::variant<std::monostate, MultiRideDriver, MultiRidePassenger>;

struct MultiRideState {
  MultiRideRole role;
  std::optional<MultiRideInvite> invite;
  std::chrono::steady_clock::time_point next_invite;

  [[nodiscard]] const MultiRideDriver* driver() const {
    return std::get_if<MultiRideDriver>(&role);
  }
  [[nodiscard]] const MultiRidePassenger* passenger() const {
    return std::get_if<MultiRidePassenger>(&role);
  }
  [[nodiscard]] bool riding_together() const {
    return !std::holds_alternative<std::monostate>(role);
  }
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_MULTI_RIDE_H_
