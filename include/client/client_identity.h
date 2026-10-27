#ifndef LONEMS_CLIENT_CLIENT_IDENTITY_H_
#define LONEMS_CLIENT_CLIENT_IDENTITY_H_

#include <array>
#include <cstddef>
#include <cstdint>

namespace lonems::client {

inline constexpr size_t kMachineIdLength = 16;
// CSystemInfo::Init, sent by CheckPassword (CP 67) and MigrateIn (CP 40)
using MachineId = std::array<uint8_t, kMachineIdLength>;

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
