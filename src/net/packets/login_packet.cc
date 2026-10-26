#include "net/packets/login_packet.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <ranges>
#include <span>

#include "account/account.h"
#include "game/character/character_data.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "server/server_config.h"
#include "util/time.h"
#include "world/world_information.h"

namespace lonems::net::packets::login {

namespace {

// OnWorldInformation 0x9D8650: a negative world id ends the list.
constexpr uint8_t kWorldInformationEndId = 0xFF;
// OnCheckPasswordResult 0x9DD2B0: nRegStatID when no account was found.
constexpr uint8_t kNoAccountRegStatId = 0;
// OnCheckPasswordResult: nUseDay when no account was found.
constexpr int32_t kNoAccountUseDay = 0;

void EncodeResultHeader(net::OutPacket& packet, CheckPasswordResultCode code,
                        uint8_t reg_stat_id, int32_t use_day) {
  packet.Encode1(static_cast<uint8_t>(code));
  packet.Encode1(reg_stat_id);
  packet.Encode4(static_cast<uint32_t>(use_day));
}

void EncodeRaceSelectOrder(net::OutPacket& packet) {
  packet.Encode1(server::kRaceSelectOrder.has_value() ? 1 : 0);
  if (!server::kRaceSelectOrder.has_value()) {
    return;
  }
  const server::RaceSelectOrder& order = *server::kRaceSelectOrder;
  packet.Encode1(order.value_1384);
  for (const server::RaceSelectEntry& race : order.races) {
    packet.Encode1(race.enabled ? 1 : 0);
    packet.Encode2(race.order);
  }
}

}  // namespace

net::OutPacket AuthServer(const bool use_auth_server) {
  net::OutPacket packet(net::opcode::Server::kAuthServer);
  packet.Encode1(use_auth_server ? 1 : 0);
  return packet;
}

net::OutPacket CheckPasswordResult(CheckPasswordResultCode code) {
  net::OutPacket packet(net::opcode::Server::kCheckPasswordResult);
  EncodeResultHeader(packet, code, kNoAccountRegStatId, kNoAccountUseDay);
  return packet;
}

net::OutPacket CheckPasswordResultBlocked(const account::Account& account) {
  net::OutPacket packet(net::opcode::Server::kCheckPasswordResult);
  EncodeResultHeader(packet, CheckPasswordResultCode::kBlocked,
                     account.reg_stat_id(), account.use_day());
  packet.Encode1(account.block_reason());
  packet.Encode8(
      static_cast<uint64_t>(util::ToFileTime(account.block_expire())));
  return packet;
}

// Account fields go to CWvsContext through sub_9D3480; the tail to CLogin.
net::OutPacket CheckPasswordResultSuccess(const account::Account& account,
                                          PinStep pin_step, LoginOpt login_opt,
                                          const ClientKey& client_key) {
  net::OutPacket packet(net::opcode::Server::kCheckPasswordResult);
  EncodeResultHeader(packet, CheckPasswordResultCode::kSuccess,
                     account.reg_stat_id(), account.use_day());
  packet.Encode4(account.id());
  packet.Encode1(account.gender());
  packet.Encode1(account.grade_code());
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
  packet.Encode1(account.login_flag_1340());
  packet.Encode4(static_cast<uint32_t>(server::kShiningStarCount));
  packet.Encode1(static_cast<uint8_t>(pin_step));
  packet.Encode1(static_cast<uint8_t>(login_opt));
  packet.EncodeBuffer(client_key);
  return packet;
}

net::OutPacket SetAccountResult(uint8_t gender, SetAccountResultCode code) {
  net::OutPacket packet(net::opcode::Server::kSetAccountResult);
  packet.Encode1(gender);
  packet.Encode1(static_cast<uint8_t>(code));
  return packet;
}

net::OutPacket CheckPinCodeResult(PinCodeResultCode code) {
  net::OutPacket packet(net::opcode::Server::kCheckPinCodeResult);
  packet.Encode1(static_cast<uint8_t>(code));
  return packet;
}

net::OutPacket UpdatePinCodeResult(UpdatePinCodeResultCode code) {
  net::OutPacket packet(net::opcode::Server::kUpdatePinCodeResult);
  packet.Encode1(static_cast<uint8_t>(code));
  return packet;
}

net::OutPacket WorldInformation(const world::WorldInformation& world) {
  net::OutPacket packet(net::opcode::Server::kWorldInformation);
  world.Encode(packet);
  return packet;
}

net::OutPacket WorldInformationEnd(WorldListResult result) {
  net::OutPacket packet(net::opcode::Server::kWorldInformation);
  packet.Encode1(kWorldInformationEndId);
  packet.Encode1(static_cast<uint8_t>(result));
  return packet;
}

net::OutPacket CheckUserLimitResult(world::UserLimitWarning warning,
                                    uint8_t populate_level) {
  net::OutPacket packet(net::opcode::Server::kCheckUserLimitResult);
  packet.Encode1(static_cast<uint8_t>(warning));
  packet.Encode1(populate_level);
  return packet;
}

net::OutPacket SelectWorldResult(SelectWorldResultCode code) {
  net::OutPacket packet(net::opcode::Server::kSelectWorldResult);
  packet.Encode1(static_cast<uint8_t>(code));
  return packet;
}

// Reserved deletes count down from the first FILETIME; the tail is CLogin's.
net::OutPacket SelectWorldResultSuccess(
    const account::Account& account, LoginOpt login_opt,
    std::span<const game::character::CharacterData> characters,
    int64_t now_unix_millis) {
  net::OutPacket packet(net::opcode::Server::kSelectWorldResult);
  const auto server_time =
      static_cast<uint64_t>(util::UnixMillisToFileTime(now_unix_millis));
  const auto reserved = [](const game::character::CharacterData& character) {
    return character.reserved_delete_at() != 0;
  };
  packet.Encode1(static_cast<uint8_t>(SelectWorldResultCode::kSuccess));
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
  packet.Encode1(static_cast<uint8_t>(login_opt));
  packet.Encode1(server::kQuerySsnOnCreateNewCharacter ? 1 : 0);
  packet.Encode4(account.character_slots());
  packet.Encode4(static_cast<uint32_t>(account.buy_char_count()));
  packet.Encode4(static_cast<uint32_t>(server::kEventNewCharJob));
  packet.Encode4(static_cast<uint32_t>(server_time >> 32U));
  packet.Encode4(static_cast<uint32_t>(server_time));
  packet.Encode1(account.rename_count());
  return packet;
}

}  // namespace lonems::net::packets::login
