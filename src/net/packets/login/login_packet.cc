#include "net/packets/login/login_packet.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <ranges>
#include <span>
#include <string_view>
#include <utility>

#include "account/account.h"
#include "game/alba/alba.h"
#include "game/character/character_data.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "server/server_config.h"
#include "server/server_settings.h"
#include "util/time.h"
#include "world/world_information.h"

namespace lonems::net::packets::login {

namespace {

// OnWorldInformation 0x9D8650: a negative world id ends the list
constexpr uint8_t kWorldInformationEndId = 0xFF;
// OnCheckPasswordResult 0x9DD2B0: nRegStatID when no account was found
constexpr uint8_t kNoAccountRegStatId = 0;
// OnCheckPasswordResult: nUseDay when no account was found
constexpr int32_t kNoAccountUseDay = 0;
// OnSelectCharacterResult 0x9E04DC: the error detail, read only for 12
constexpr uint8_t kSelectCharacterNoDetail = 0;
// OnSelectCharacterResult 0x9E0A4D: bit 1 of this byte is m_bPremium
constexpr uint8_t kPremiumFlag = 0x02;
// OnSelectCharacterResult 0x9E09A6: a byte the client reads and drops
constexpr uint8_t kUnusedSelectCharacterByte = 0;
// OnSelectCharacterResult 0x9E09B4: 8 bytes read into a dropped local
constexpr std::array<uint8_t, 8> kUnusedSelectCharacterBuffer{};

void EncodeResultHeader(OutPacket& packet, const CheckPasswordResultCode code,
                        const uint8_t reg_stat_id, const int32_t use_day) {
  packet.Encode1(std::to_underlying(code));
  packet.Encode1(reg_stat_id);
  packet.Encode4(static_cast<uint32_t>(use_day));
}

// CLogin::OnCheckPasswordResult reads the race table only after a nonzero u8
constexpr bool kSendRaceSelectOrder = true;

void EncodeRaceSelectOrder(OutPacket& packet) {
  packet.Encode1(kSendRaceSelectOrder ? 1 : 0);
  const auto [race_select_order, races] =
      server::GetServerSettings().MakeRaceSelectOrder();
  packet.Encode1(race_select_order);
  for (const auto& [enabled, disabled_race_reason] : races) {
    packet.Encode1(enabled ? 1 : 0);
    packet.Encode2(disabled_race_reason);
  }
}

}  // namespace

OutPacket AuthServer(const bool use_auth_server) {
  OutPacket packet(opcode::Server::kAuthServer);
  packet.Encode1(use_auth_server ? 1 : 0);
  return packet;
}

OutPacket CheckPasswordResult(const CheckPasswordResultCode code) {
  OutPacket packet(opcode::Server::kCheckPasswordResult);
  EncodeResultHeader(packet, code, kNoAccountRegStatId, kNoAccountUseDay);
  return packet;
}

OutPacket CheckPasswordResultBlocked(const account::Account& account) {
  OutPacket packet(opcode::Server::kCheckPasswordResult);
  EncodeResultHeader(packet, CheckPasswordResultCode::kBlocked,
                     account.reg_stat_id(), account.use_day());
  packet.Encode1(account.block_reason());
  packet.Encode8(
      static_cast<uint64_t>(util::ToFileTime(account.block_expire())));
  return packet;
}

OutPacket CheckPasswordResultMachineBlocked(const uint8_t block_reason,
                                            const int64_t block_expire) {
  OutPacket packet(opcode::Server::kCheckPasswordResult);
  EncodeResultHeader(packet, CheckPasswordResultCode::kBlocked,
                     kNoAccountRegStatId, kNoAccountUseDay);
  packet.Encode1(block_reason);
  packet.Encode8(static_cast<uint64_t>(util::ToFileTime(block_expire)));
  return packet;
}

// Account fields go to CWvsContext::SetAccountInfo 0x9D3480, the tail to CLogin
OutPacket CheckPasswordResultSuccess(const account::Account& account,
                                     PinStep pin_step, LoginOpt login_opt,
                                     const client::ClientKey& client_key) {
  OutPacket packet(opcode::Server::kCheckPasswordResult);
  EncodeResultHeader(packet, CheckPasswordResultCode::kSuccess,
                     account.reg_stat_id(), account.use_day());
  packet.Encode4(account.id());
  packet.Encode1(account.gender());
  // Hardcode grade_code to 0 so admin accounts can trade or drop
  packet.Encode1(0);
  packet.Encode4(account.sub_grade_code());
  packet.Encode4(static_cast<uint32_t>(account.vip_grade()));
  packet.Encode1(account.country_id());
  packet.EncodeStr(account.name());
  packet.Encode1(account.purchase_exp());
  packet.Encode1(account.chat_block_reason());
  packet.Encode8(
      static_cast<uint64_t>(util::ToFileTime(account.chat_unblock_at())));
  packet.Encode8(static_cast<uint64_t>(util::ToFileTime(account.created_at())));
  packet.Encode4(account.character_slots());
  if (!account.has_gender()) {
    return packet;
  }
  EncodeRaceSelectOrder(packet);
  packet.Encode1(account.is_begining_user());
  packet.Encode4(static_cast<uint32_t>(server::kShiningStarCount));
  packet.Encode1(std::to_underlying(pin_step));
  packet.Encode1(std::to_underlying(login_opt));
  packet.EncodeBuffer(client_key);
  return packet;
}

OutPacket SetAccountResult(const uint8_t gender,
                           const SetAccountResultCode code) {
  OutPacket packet(opcode::Server::kSetAccountResult);
  packet.Encode1(gender);
  packet.Encode1(std::to_underlying(code));
  return packet;
}

OutPacket CheckPinCodeResult(const PinCodeResultCode code) {
  OutPacket packet(opcode::Server::kCheckPinCodeResult);
  packet.Encode1(std::to_underlying(code));
  return packet;
}

OutPacket UpdatePinCodeResult(const UpdatePinCodeResultCode code) {
  OutPacket packet(opcode::Server::kUpdatePinCodeResult);
  packet.Encode1(std::to_underlying(code));
  return packet;
}

OutPacket WorldInformation(const world::WorldInformation& world) {
  OutPacket packet(opcode::Server::kWorldInformation);
  world.Encode(packet);
  return packet;
}

OutPacket WorldInformationEnd(const WorldListResult result) {
  OutPacket packet(opcode::Server::kWorldInformation);
  packet.Encode1(kWorldInformationEndId);
  packet.Encode1(std::to_underlying(result));
  return packet;
}

OutPacket CheckUserLimitResult(const world::UserLimitWarning warning,
                               const uint8_t populate_level) {
  OutPacket packet(opcode::Server::kCheckUserLimitResult);
  packet.Encode1(std::to_underlying(warning));
  packet.Encode1(populate_level);
  return packet;
}

OutPacket SelectWorldResult(const SelectWorldResultCode code) {
  OutPacket packet(opcode::Server::kSelectWorldResult);
  packet.Encode1(std::to_underlying(code));
  return packet;
}

// Reserved deletes count down from the first FILETIME. The tail is CLogin's
OutPacket SelectWorldResultSuccess(
    const account::Account& account, LoginOpt login_opt,
    const std::span<const game::character::CharacterData> characters,
    const int64_t now_unix_millis) {
  OutPacket packet(opcode::Server::kSelectWorldResult);
  const auto server_time =
      static_cast<uint64_t>(util::UnixMillisToFileTime(now_unix_millis));
  const auto reserved = [](const game::character::CharacterData& character) {
    return character.reserved_delete_at() != 0;
  };
  packet.Encode1(std::to_underlying(SelectWorldResultCode::kSuccess));
  packet.Encode4(
      static_cast<uint32_t>(std::ranges::count_if(characters, reserved)));
  packet.Encode8(server_time);
  for (const game::character::CharacterData& character :
       characters | std::views::filter(reserved)) {
    packet.Encode4(character.id());
    packet.Encode8(static_cast<uint64_t>(
        util::ToFileTime(character.reserved_delete_at())));
  }
  packet.Encode1(static_cast<uint8_t>(characters.size()));
  for (const game::character::CharacterData& character : characters) {
    character.MakeAvatarData().Encode(packet);
    packet.Encode1(character.on_family() ? 1 : 0);
    packet.Encode1(character.rank().ranked() ? 1 : 0);
    if (character.rank().ranked()) {
      character.rank().Encode(packet);
    }
  }
  packet.Encode1(std::to_underlying(login_opt));
  packet.Encode1(server::kQuerySsnOnCreateNewCharacter ? 1 : 0);
  packet.Encode4(account.character_slots());
  packet.Encode4(static_cast<uint32_t>(account.buy_char_count()));
  packet.Encode4(static_cast<uint32_t>(server::kEventNewCharJob));
  packet.Encode4(static_cast<uint32_t>(server_time >> 32U));
  packet.Encode4(static_cast<uint32_t>(server_time));
  packet.Encode1(account.rename_count());
  return packet;
}

OutPacket CheckDuplicatedIdResult(const std::string_view name,
                                  const CheckDuplicatedIdResultCode code) {
  OutPacket packet(opcode::Server::kCheckDuplicatedIDResult);
  packet.EncodeStr(name);
  packet.Encode1(std::to_underlying(code));
  return packet;
}

OutPacket CreateNewCharacterResult(const CreateNewCharacterResultCode code) {
  OutPacket packet(opcode::Server::kCreateNewCharacterResult);
  packet.Encode1(std::to_underlying(code));
  return packet;
}

OutPacket CreateNewCharacterResultSuccess(
    const game::character::CharacterData& character) {
  OutPacket packet(opcode::Server::kCreateNewCharacterResult);
  packet.Encode1(std::to_underlying(CreateNewCharacterResultCode::kSuccess));
  character.MakeAvatarData().Encode(packet);
  return packet;
}

OutPacket SelectCharacterResult(const SelectCharacterResultCode code) {
  OutPacket packet(opcode::Server::kSelectCharacterResult);
  packet.Encode1(std::to_underlying(code));
  packet.Encode1(kSelectCharacterNoDetail);
  return packet;
}

// The client ignores it unless character_id is in its character list
OutPacket SelectCharacterResultSuccess(
    const std::array<uint8_t, 4>& address, const uint16_t port,
    const std::array<uint8_t, 4>& chat_address, const uint16_t chat_port,
    const uint32_t character_id) {
  OutPacket packet(opcode::Server::kSelectCharacterResult);
  packet.Encode1(std::to_underlying(SelectCharacterResultCode::kSuccess));
  packet.Encode1(kSelectCharacterNoDetail);
  packet.EncodeBuffer(address);
  packet.Encode2(port);
  packet.EncodeBuffer(chat_address);
  packet.Encode2(chat_port);
  packet.Encode4(character_id);
  packet.Encode1(server::kPremium ? kPremiumFlag : 0);
  packet.Encode4(server::kPremiumArgument);
  packet.Encode1(kUnusedSelectCharacterByte);
  packet.EncodeBuffer(kUnusedSelectCharacterBuffer);
  return packet;
}

OutPacket CheckSpwResult(const CheckSpwResultCode code) {
  OutPacket packet(opcode::Server::kCheckSPWResult);
  packet.Encode1(std::to_underlying(code));
  return packet;
}

OutPacket DeleteCharacterResult(const uint32_t character_id,
                                DeleteCharacterResultCode code) {
  OutPacket packet(net::opcode::Server::kDeleteCharacterResult);
  packet.Encode4(character_id);
  packet.Encode1(std::to_underlying(code));
  return packet;
}

OutPacket ReservedDeleteCharacterCancelResult(
    const uint32_t character_id, ReservedDeleteCharacterCancelResultCode code) {
  OutPacket packet(opcode::Server::kReservedDeleteCharacterCancelResult);
  packet.Encode4(character_id);
  packet.Encode1(std::to_underlying(code));
  return packet;
}

// CUIAlba::SendAlbaRequest 0xDBC940
void AlbaRequest::Decode(InPacket& packet) {
  type = packet.Decode1();
  character_id = packet.Decode4();
  activity_id = packet.Decode1();
}

// CLogin::OnAlbaResult 0x9DCFD0
OutPacket AlbaResult(const uint32_t character_id, const AlbaResultCode code,
                     const game::alba::AlbaState& state) {
  OutPacket packet(opcode::Server::kAlbaResult);
  packet.Encode4(character_id);
  packet.Encode1(std::to_underlying(code));
  if (code == AlbaResultCode::kSuccess) {
    state.Encode(packet);
  }
  return packet;
}

}  // namespace lonems::net::packets::login
