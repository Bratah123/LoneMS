#ifndef LONEMS_NET_PACKETS_LOGIN_PACKET_H_
#define LONEMS_NET_PACKETS_LOGIN_PACKET_H_

#include <array>
#include <cstdint>
#include <span>

#include "account/account.h"
#include "net/packet.h"
#include "world/world.h"
#include "world/world_information.h"

namespace lonems::net::packets::login {

enum class CheckPasswordResultCode : uint8_t {
  kSuccess = 0,
  kBlocked = 2,
  kIncorrectPassword = 4,
  kNotRegistered = 5,
  kSystemError = 6,
  kAlreadyConnected = 7,
};

enum class PinCodeResultCode : uint8_t {
  kAccepted = 0,
  kRegister = 1,
  kInvalid = 2,
  kSystemError = 3,
  kEnter = 4,
  kAlreadyConnected = 7,
};

// OnCheckPasswordResult 0x9DD2B0: kRequired sends CP 33 (PIN), else CP 35.
enum class PinStep : uint8_t {
  kRequired = 0,
  kSkipped = 1,
};

// CLogin_OnSetAccountResult 0x9D4B80: kFailed shows "Try Again!".
enum class SetAccountResultCode : uint8_t {
  kFailed = 0,
  kSucceeded = 1,
};

// CLogin_OnUpdatePinCodeResult 0x9CF4F0: nonzero shows login error 15.
enum class UpdatePinCodeResultCode : uint8_t {
  kSucceeded = 0,
  kFailed = 1,
};

// CLogin::SetLoginOpt (CLogin+912), read by CLogin_SendSelectCharPacket.
enum class LoginOpt : uint8_t {
  kRegisterPic = 0,
  kEnterPic = 1,
  kNoPic = 2,
};

// CLogin::OnWorldInformation 0x9D8650: nonzero shows login error 67.
enum class WorldListResult : uint8_t {
  kSucceeded = 0,
};

// CLogin::OnSelectWorldResult 0x9DF240: 0 reads the list, 6 shows error 15.
enum class SelectWorldResultCode : uint8_t {
  kSuccess = 0,
  kSystemError = 6,
};

// OnSelectWorldResult -> sub_9D0730, CLogin m_mReservedDeleteCharacter.
struct ReservedDeleteCharacter {
  uint32_t character_id = 0;
  int64_t reserved_at = 0;
};

using ClientKey = std::array<uint8_t, 8>;

[[nodiscard]] net::OutPacket AuthServer(bool use_auth_server);

[[nodiscard]] net::OutPacket CheckPasswordResult(CheckPasswordResultCode code);

[[nodiscard]] net::OutPacket CheckPasswordResultBlocked(
    const account::Account& account);

[[nodiscard]] net::OutPacket CheckPasswordResultSuccess(
    const account::Account& account, PinStep pin_step, LoginOpt login_opt,
    const ClientKey& client_key);

[[nodiscard]] net::OutPacket SetAccountResult(uint8_t gender,
                                              SetAccountResultCode code);

[[nodiscard]] net::OutPacket CheckPinCodeResult(PinCodeResultCode code);

[[nodiscard]] net::OutPacket UpdatePinCodeResult(UpdatePinCodeResultCode code);

[[nodiscard]] net::OutPacket WorldInformation(
    const world::WorldInformation& world);

[[nodiscard]] net::OutPacket WorldInformationEnd(WorldListResult result);

[[nodiscard]] net::OutPacket CheckUserLimitResult(
    world::UserLimitWarning warning, uint8_t populate_level);

[[nodiscard]] net::OutPacket SelectWorldResult(SelectWorldResultCode code);

[[nodiscard]] net::OutPacket SelectWorldResultSuccess(
    const account::Account& account, LoginOpt login_opt,
    std::span<const ReservedDeleteCharacter> reserved_deletes,
    int64_t now_unix_millis);

}  // namespace lonems::net::packets::login

#endif  // LONEMS_NET_PACKETS_LOGIN_PACKET_H_
