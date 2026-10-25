#ifndef LONEMS_NET_OPCODES_H_
#define LONEMS_NET_OPCODES_H_

#include <cstdint>
#include <string_view>

namespace lonems::net {

inline constexpr int32_t kUnknownOpcode = -999;

namespace opcode {

enum class Client : int32_t {
  // Not found in the v162.4 IDB yet.
  kUseAuthServer = kUnknownOpcode,
  // CLogin_SendCheckPasswordPacket 0x9DC1B0, COutPacket at 0x9DC58F.
  kCheckPassword = 67,
  // CLogin_Init 0x9D8E90, empty, at its end; meaning unknown, needs no reply.
  kLoginInitRequest = 58,
  // CLogin_SendCheckPasswordPacket 0x9DC1B0 @0x9DC385, NMCO LoginAuth failed.
  kNmcoLoginAuthFailed = 79,
  // CLogin_SendSetGenderPacket 0x9D1D10.
  kSetGender = 32,
  // CLogin::OnCheckPasswordResult 0x9DD2B0, CLogin_OnCheckPinCodeResult.
  kCheckPinCode = 33,
  // CLogin_OnCheckPinCodeResult 0x9DB3B0, case 1 (register a PIN).
  kUpdatePinCode = 34,
  // CLogin_OnCheckPinCodeResult 0x9DB3B0, case 0 (PIN accepted).
  kWorldRequest = 35,
  // CLogin_SendCheckUserLimitPacket 0x9D15B0, COutPacket at 0x9D15FB.
  kCheckUserLimit = 30,
  // Not found in the v162.4 IDB yet.
  kSelectWorld = kUnknownOpcode,
  // CLogin_SendSelectCharPacket 0x9DA9B0, COutPacket at 0x9DADFB.
  kSelectCharacter = 72,
  // CLogin_SendCheckDuplicatedIDPacket 0x9D4000, COutPacket at 0x9D409D.
  kCheckDuplicatedID = 41,
  // CLogin_SendNewCharPacket 0x9D51A0, COutPacket at 0x9D5279.
  kCreateNewCharacter = 81,
  // CLogin_SendDeleteCharPacket 0x9D3970, COutPacket at 0x9D3B7B.
  kDeleteCharacter = 45,
  // CClientSocket_OnConnect 0x6106C0, migrate branch at 0x611107.
  kMigrateIn = 40,
  // CClientSocket_OnCheckAliveAck 0x612C70 @0x612C9C, reply to Server 34.
  kAliveAck = 76,
  // CClientSocket_SendPermissionRequest 0x60E3C0, sent from OnConnect.
  kPermissionRequest = 66,
  // CSecurityClient method 0x1738190 (descriptive name), called by OnConnect.
  kSecurityClientLocale = 50,
  // Not found in the v162.4 IDB yet.
  kExceptionLog = kUnknownOpcode,
};

enum class Server : int32_t {
  // Not found in CLogin::OnPacket 0x9E18F0.
  kAuthServer = kUnknownOpcode,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnCheckPasswordResult 0x9DD2B0.
  kCheckPasswordResult = 0,
  // CLogin::OnPacket 0x9E18F0 -> CLogin_OnSetAccountResult 0x9D4B80.
  kSetAccountResult = 5,
  // CLogin::OnPacket 0x9E18F0 -> CLogin_OnCheckPinCodeResult 0x9DB3B0.
  kCheckPinCodeResult = 7,
  // CLogin::OnPacket 0x9E18F0 -> CLogin_OnUpdatePinCodeResult 0x9CF4F0.
  kUpdatePinCodeResult = 8,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnWorldInformation 0x9D8650.
  kWorldInformation = 9,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnLatestConnectedWorld 0x9CEF90.
  kLatestConnectedWorld = 28,
  // Not named yet; CLogin::OnPacket cases 1, 4-8 are unnamed handlers.
  kCheckUserLimitResult = kUnknownOpcode,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnSelectWorldResult 0x9DF240.
  kSelectWorldResult = 10,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnSelectCharacterResult 0x9E0480.
  kSelectCharacterResult = 11,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnCheckDuplicatedIDResult 0x9D41F0.
  kCheckDuplicatedIDResult = 12,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnCreateNewCharacterResult 0x9D8AD0.
  kCreateNewCharacterResult = 13,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnDeleteCharacterResult 0x9DFEF0.
  kDeleteCharacterResult = 14,
  // ProcessPacket 0x612E90 trace -> CClientSocket_OnCheckAliveAck 0x612C70.
  kAliveReq = 34,
  // CStage::OnPacket 0xCF8720 -> CStage::OnSetField 0xCF6240.
  kSetField = 362,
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

[[nodiscard]] std::string_view OpcodeName(opcode::Client opcode);
[[nodiscard]] std::string_view OpcodeName(opcode::Server opcode);

}  // namespace lonems::net

#endif  // LONEMS_NET_OPCODES_H_
