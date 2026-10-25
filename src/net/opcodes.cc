#include "net/opcodes.h"

#include <string_view>

namespace lonems::net {

std::string_view OpcodeName(opcode::Client opcode) {
  using enum opcode::Client;
  switch (opcode) {
    case static_cast<opcode::Client>(kUnknownOpcode):
      return {};
    case kCheckPassword:
      return "kCheckPassword";
    case kLoginInitRequest:
      return "kLoginInitRequest";
    case kNmcoLoginAuthFailed:
      return "kNmcoLoginAuthFailed";
    case kSetGender:
      return "kSetGender";
    case kCheckPinCode:
      return "kCheckPinCode";
    case kUpdatePinCode:
      return "kUpdatePinCode";
    case kWorldRequest:
      return "kWorldRequest";
    case kCheckUserLimit:
      return "kCheckUserLimit";
    case kSelectCharacter:
      return "kSelectCharacter";
    case kCheckDuplicatedID:
      return "kCheckDuplicatedID";
    case kCreateNewCharacter:
      return "kCreateNewCharacter";
    case kDeleteCharacter:
      return "kDeleteCharacter";
    case kMigrateIn:
      return "kMigrateIn";
    case kAliveAck:
      return "kAliveAck";
    case kPermissionRequest:
      return "kPermissionRequest";
    case kSecurityClientLocale:
      return "kSecurityClientLocale";
  }
  return {};
}

std::string_view OpcodeName(opcode::Server opcode) {
  using enum opcode::Server;
  switch (opcode) {
    case static_cast<opcode::Server>(kUnknownOpcode):
      return {};
    case kCheckPasswordResult:
      return "kCheckPasswordResult";
    case kSetAccountResult:
      return "kSetAccountResult";
    case kCheckPinCodeResult:
      return "kCheckPinCodeResult";
    case kUpdatePinCodeResult:
      return "kUpdatePinCodeResult";
    case kWorldInformation:
      return "kWorldInformation";
    case kLatestConnectedWorld:
      return "kLatestConnectedWorld";
    case kSelectWorldResult:
      return "kSelectWorldResult";
    case kSelectCharacterResult:
      return "kSelectCharacterResult";
    case kCheckDuplicatedIDResult:
      return "kCheckDuplicatedIDResult";
    case kCreateNewCharacterResult:
      return "kCreateNewCharacterResult";
    case kDeleteCharacterResult:
      return "kDeleteCharacterResult";
    case kAliveReq:
      return "kAliveReq";
    case kSetField:
      return "kSetField";
  }
  return {};
}

}  // namespace lonems::net
