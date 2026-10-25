#ifndef LONEMS_NET_OPCODES_H_
#define LONEMS_NET_OPCODES_H_

#include <cstdint>

namespace lonems::net {

inline constexpr int32_t kUnknownOpcode = -999;

enum class ClientOpcode : int32_t {
  kCheckPassword = kUnknownOpcode,
  kWorldRequest = kUnknownOpcode,
  kCheckUserLimit = kUnknownOpcode,
  kSelectWorld = kUnknownOpcode,
  kSelectCharacter = kUnknownOpcode,
  kCheckDuplicatedID = kUnknownOpcode,
  kCreateNewCharacter = kUnknownOpcode,
  kDeleteCharacter = kUnknownOpcode,
  kMigrateIn = kUnknownOpcode,
  kAliveAck = kUnknownOpcode,
  kExceptionLog = kUnknownOpcode,
};

enum class ServerOpcode : int32_t {
  kCheckPasswordResult = kUnknownOpcode,
  kWorldInformation = kUnknownOpcode,
  kLatestConnectedWorld = kUnknownOpcode,
  kCheckUserLimitResult = kUnknownOpcode,
  kSelectWorldResult = kUnknownOpcode,
  kSelectCharacterResult = kUnknownOpcode,
  kCheckDuplicatedIDResult = kUnknownOpcode,
  kCreateNewCharacterResult = kUnknownOpcode,
  kDeleteCharacterResult = kUnknownOpcode,
  kAliveReq = kUnknownOpcode,
  kSetField = kUnknownOpcode,
};

constexpr bool IsKnown(ClientOpcode opcode) {
  return static_cast<int32_t>(opcode) >= 0 &&
         static_cast<int32_t>(opcode) <= 0xFFFF;
}

constexpr bool IsKnown(ServerOpcode opcode) {
  return static_cast<int32_t>(opcode) >= 0 &&
         static_cast<int32_t>(opcode) <= 0xFFFF;
}

}  // namespace lonems::net

#endif  // LONEMS_NET_OPCODES_H_
