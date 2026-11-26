#ifndef LONEMS_NET_PACKETS_LOGIN_LOGIN_PACKET_H_
#define LONEMS_NET_PACKETS_LOGIN_LOGIN_PACKET_H_

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "account/account.h"
#include "client/client_identity.h"
#include "game/alba/alba.h"
#include "game/character/character_data.h"
#include "net/packet.h"
#include "world/world.h"
#include "world/world_information.h"

namespace lonems::net::packets::login {

// CLogin::OnCheckPasswordResult 0x9DD2B0 first byte
enum class CheckPasswordResultCode : uint8_t {
  kSuccess = 0,
  kBlocked = 2,
  kAbandoned = 3,
  kIncorrectPassword = 4,
  kNotRegistered = 5,
  kSystemError = 6,
  kAlreadyConnected = 7,
  kNotConnectableWorld = 8,
  kUnknown = 9,
  kTimeout = 10,
  kNotAdult = 11,
  kAuthFail = 12,
  kImpossibleIp = 13,
  kNotAuthorizedNexonId = 14,
  kNoNexonId = 15,
  kIncorrectSsn2 = 16,
  kIncorrectSsn2Alternate = 21,
  kConfirmEula = 23,
  kDownloadFullClient = 27,
  kTransferredToNxEmailId = 40,
  kUntransferredToNxEmailId = 41,
  kUnauthorizedUser = 45,
  kSelectiveShutdowned = 50,
  kOtpRequired = 52,
  kGuestServiceClosed = 53,
  kChangeNewOtp = 63,
  kBlockedByServiceArea = 64,
  kProtectAccount = 68,
  kProtectSsoLogin = 73,
};

enum class PinCodeResultCode : uint8_t {
  kAccepted = 0,
  kRegister = 1,
  kInvalid = 2,
  kSystemError = 3,
  kEnter = 4,
  kAlreadyConnected = 7,
};

// OnCheckPasswordResult 0x9DD2B0: kRequired sends CP 33 (PIN), else CP 35
enum class PinStep : uint8_t {
  kRequired = 0,
  kSkipped = 1,
};

// CLogin_OnSetAccountResult 0x9D4B80: kFailed shows "Try Again!"
enum class SetAccountResultCode : uint8_t {
  kFailed = 0,
  kSucceeded = 1,
};

// CLogin_OnUpdatePinCodeResult 0x9CF4F0: nonzero shows login error 15
enum class UpdatePinCodeResultCode : uint8_t {
  kSucceeded = 0,
  kFailed = 1,
};

// CLogin::SetLoginOpt (CLogin+912), read by CLogin_SendSelectCharPacket
enum class LoginOpt : uint8_t {
  kRegisterPic = 0,
  kEnterPic = 1,
  kNoPic = 2,
  kNoPicAlternate = 3,
  kPromptChangePic = 4,
  kChangePic = 5,
  kPicNotice908 = 6,
};

// CLogin::OnWorldInformation 0x9D8650: nonzero shows login error 67
enum class WorldListResult : uint8_t {
  kSucceeded = 0,
  kFailed = 1,
};

// CLogin::OnSelectWorldResult 0x9DF240: 0 reads the list, 6 shows error 15
enum class SelectWorldResultCode : uint8_t {
  kSuccess = 0,
  kBlocked = 2,
  kAbandoned = 3,
  kIncorrectPassword = 4,
  kNotRegistered = 5,
  kSystemError = 6,
  kAlreadyConnected = 7,
  kNotConnectableWorld = 8,
  kUnknown = 9,
  kTimeout = 10,
  kNotAdult = 11,
  kAuthFail = 12,
  kImpossibleIp = 13,
  kNotAuthorizedNexonId = 14,
  kNoNexonId = 15,
  kIncorrectSsn2 = 16,
  kWebAuthNeeded = 17,
  kIncorrectSsn2Alternate = 21,
  kContinueWorldSelection = 23,
  kOverCountErrOtp = 25,
  kTransferredToNxEmailId = 40,
  kUntransferredToNxEmailId = 41,
  kUnauthorizedUser = 45,
  kSelectiveShutdowned = 50,
  kOtpRequired = 52,
  kGuestServiceClosed = 53,
  kChangeNewOtp = 63,
  kBlockedByServiceArea = 64,
  kProtectAccount = 68,
  kProtectSsoLogin = 73,
};

// CLogin::OnCheckDuplicatedIDResult 0x9D41F0: 0 keeps the name, 1 shows
// login error 5, 2 error 10, any other value error 18
enum class CheckDuplicatedIdResultCode : uint8_t {
  kAvailable = 0,
  kInUse = 1,
  kInvalid = 2,
  kSystemError = 3,
};

// CLogin::OnCreateNewCharacterResult 0x9D8AD0: 0 reads AvatarData 30 shows
// login error 10, 75 error 9, any value it does not list error 18
enum class CreateNewCharacterResultCode : uint8_t {
  kSuccess = 0,
  kSystemError = 1,
  kTimeout = 10,
  kTransferPending = 26,
  kInvalidName = 30,
  kEventNewCharacterExpireFail = 49,
  kMergeWorldCreateCharacterBanned = 62,
  kSuccessWithSlotIncrease = 74,
  kNoEmptySlot = 75,
};

// CLogin::OnDeleteCharacterResult 0x9DFEF0: other values disconnect
enum class DeleteCharacterResultCode : uint8_t {
  kSuccess = 0,
  kDbFail = 6,
  kUnknown = 9,
  kTimeout = 10,
  kDeleteCharacterFailedOnGuildMaster = 18,
  kIncorrectSpw = 20,
  kSamePasswordAndSpw = 22,
  kWrongOtp = 24,
  kSystemErr = 26,
  kDeleteCharacterFailedOnFamily = 29,
  kOtpReissuing = 35,
  kOtpInfoNotExist = 36,
  kDeleteCharacterFailedHasEntrustedShop = 38,
  kDeleteCharacterFailedProtectedItem = 44,
  kNonownerRequest = 51,
  kNotActiveAccount = 56,
  kAntiMacroReq = 69,
  kAntiMacroCreateFailed = 70,
  kAntiMacroIncorrect = 71,
};

// CLogin::OnSelectCharacterResult 0x9E0480: 67 shows login error 15
enum class SelectCharacterResultCode : uint8_t {
  kSuccess = 0,
  kAuthFail = 12,
  kContinueCharacterSelection = 23,
  kAlbaPerform = 39,
  kDupMachineId = 55,
  kSystemError = 67,
};

// CLogin::OnCheckSPWResult 0x9D4550: any value shows login error 93
enum class CheckSpwResultCode : uint8_t {
  kSuccess = 0,
  kIncorrectSpw = 20,
  kIncorrectSpw5th = 58,
};

// CLogin::OnReservedDeleteCharacterCancelResult 0x9CF020: others disconnect
enum class ReservedDeleteCharacterCancelResultCode : uint8_t {
  kSuccess = 0,
  kDbFail = 6,
  kTimeout = 10,
};

// CUIAlba::SendAlbaRequest 0xDBC940 first byte
enum class AlbaRequestType : uint8_t {
  kSelectActivity = 1,
  kReward = 2,
};

// CLogin::OnAlbaResult 0x9DCFD0 jump table 0x9DD298
enum class AlbaResultCode : uint8_t {
  kSuccess = 0,
  kJustFinished = 1,
  kSystemError = 2,
  kReservedDelete = 3,
  kRequestFailed = 4,
};

struct AlbaRequest {
  uint8_t type = 0;
  uint32_t character_id = 0;
  uint8_t activity_id = 0;

  void Decode(InPacket& packet);
};

[[nodiscard]] OutPacket AuthServer(bool use_auth_server);

[[nodiscard]] OutPacket CheckPasswordResult(CheckPasswordResultCode code);

[[nodiscard]] OutPacket CheckPasswordResultBlocked(
    const account::Account& account);

// The block of a machine, refused before any account is looked up
[[nodiscard]] OutPacket CheckPasswordResultMachineBlocked(uint8_t block_reason,
                                                          int64_t block_expire);

[[nodiscard]] OutPacket CheckPasswordResultSuccess(
    const account::Account& account, PinStep pin_step, LoginOpt login_opt,
    const client::ClientKey& client_key);

[[nodiscard]] OutPacket SetAccountResult(uint8_t gender,
                                         SetAccountResultCode code);

[[nodiscard]] OutPacket CheckPinCodeResult(PinCodeResultCode code);

[[nodiscard]] OutPacket UpdatePinCodeResult(UpdatePinCodeResultCode code);

[[nodiscard]] OutPacket WorldInformation(const world::WorldInformation& world);

[[nodiscard]] OutPacket WorldInformationEnd(WorldListResult result);

[[nodiscard]] OutPacket CheckUserLimitResult(world::UserLimitWarning warning,
                                             uint8_t populate_level);

[[nodiscard]] OutPacket SelectWorldResult(SelectWorldResultCode code);

[[nodiscard]] OutPacket SelectWorldResultSuccess(
    const account::Account& account, LoginOpt login_opt,
    std::span<const game::character::CharacterData> characters,
    int64_t now_unix_millis);

[[nodiscard]] OutPacket CheckDuplicatedIdResult(
    std::string_view name, CheckDuplicatedIdResultCode code);

[[nodiscard]] OutPacket CreateNewCharacterResult(
    CreateNewCharacterResultCode code);

[[nodiscard]] OutPacket CreateNewCharacterResultSuccess(
    const game::character::CharacterData& character);

[[nodiscard]] OutPacket SelectCharacterResult(SelectCharacterResultCode code);

// OnSelectCharacterResult 0x9E0B98 calls CChatSocket::SetAddr only when
// the chat address and port are both nonzero
[[nodiscard]] OutPacket SelectCharacterResultSuccess(
    const std::array<uint8_t, 4>& address, uint16_t port,
    const std::array<uint8_t, 4>& chat_address, uint16_t chat_port,
    uint32_t character_id);

[[nodiscard]] OutPacket CheckSpwResult(CheckSpwResultCode code);

[[nodiscard]] net::OutPacket DeleteCharacterResult(
    uint32_t character_id, DeleteCharacterResultCode code);

[[nodiscard]] net::OutPacket ReservedDeleteCharacterCancelResult(
    uint32_t character_id, ReservedDeleteCharacterCancelResultCode code);

[[nodiscard]] OutPacket AlbaResult(uint32_t character_id, AlbaResultCode code,
                                   const game::alba::AlbaState& state = {});

}  // namespace lonems::net::packets::login

#endif  // LONEMS_NET_PACKETS_LOGIN_LOGIN_PACKET_H_
