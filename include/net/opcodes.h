#ifndef LONEMS_NET_OPCODES_H_
#define LONEMS_NET_OPCODES_H_

#include <cstdint>

namespace lonems::net {

inline constexpr int32_t kUnknownOpcode = -999;

namespace opcode {

enum class Client : int32_t {
  kUseAuthServer = kUnknownOpcode,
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

enum class Server : int32_t {
  kAuthServer = kUnknownOpcode,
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

}  // namespace opcode

constexpr bool IsKnown(opcode::Client opcode) {
  return static_cast<int32_t>(opcode) >= 0 &&
         static_cast<int32_t>(opcode) <= 0xFFFF;
}

constexpr bool IsKnown(opcode::Server opcode) {
  return static_cast<int32_t>(opcode) >= 0 &&
         static_cast<int32_t>(opcode) <= 0xFFFF;
}

}  // namespace lonems::net

#endif  // LONEMS_NET_OPCODES_H_
