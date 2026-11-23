#ifndef LONEMS_CLIENT_CLIENT_IDENTITY_H_
#define LONEMS_CLIENT_CLIENT_IDENTITY_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace lonems::client {

inline constexpr size_t kMachineIdLength = 16;
// CSystemInfo::Init, sent by CheckPassword (CP 67) and MigrateIn (CP 40)
using MachineId = std::array<uint8_t, kMachineIdLength>;

// CSystemInfo::Init 0x173D580 leaves every byte 0 when it reads no hardware
[[nodiscard]] constexpr bool IsBlankMachineId(const MachineId& machine_id) {
  return std::ranges::all_of(machine_id,
                             [](const uint8_t byte) { return byte == 0; });
}

inline constexpr size_t kClientKeyLength = 8;
// CheckPasswordResult -> CWvsContext+8713, repeated by every MigrateIn
using ClientKey = std::array<uint8_t, kClientKeyLength>;

// What every MigrateIn of this client repeats to take a migration ticket
struct ClientIdentity {
  ClientKey client_key{};
  MachineId machine_id{};

  bool operator==(const ClientIdentity&) const = default;
};

}  // namespace lonems::client

#endif  // LONEMS_CLIENT_CLIENT_IDENTITY_H_
