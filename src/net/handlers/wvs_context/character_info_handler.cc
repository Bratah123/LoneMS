#include <chrono>
#include <cstdint>

#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/character_info_packet.h"
#include "net/packets/wvs_context/star_friend_packet.h"
#include "net/packets/wvs_context/star_planet_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "user/social/user_guild.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "world/friends/star_friend.h"
#include "wz/field_info.h"

namespace lonems::server {

namespace {

// CWvsContext::SendCharacterInfoRequest 0x17067B0: CanSendExclRequest(200)
constexpr std::chrono::milliseconds kCharacterInfoRequestInterval{200};
// SendCharacterInfoRequest 0x17067B0 refuses field type 22 (KMST TUTORIAL)
constexpr int32_t kTutorialFieldType = 22;
// SendCharacterInfoRequest 0x17067B0 refuses field type 74 (ZEROTUTORIAL)
constexpr int32_t kZeroTutorialFieldType = 74;
// Callers of SendCharacterInfoRequest pass -1 or a pet slot (CPetTab)
constexpr int8_t kNoForcedPet = -1;
constexpr int8_t kLastPetSlot = 2;
// Callers pass state 0 (double click), 1 (CPetTab) or 2 (CUISkill)
constexpr uint8_t kLastUiState = 2;

[[nodiscard]] bool IsCharacterInfoField(const game::field::Field& field) {
  const int32_t type = field.field_template().field_type();
  return type != kTutorialFieldType && type != kZeroTutorialFieldType;
}

}  // namespace

// CWvsContext::SendCharacterInfoRequest 0x17067B0. A refusal sends LP 240
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserCharacterInfoRequest) {
  net::packets::character_info::CharacterInfoRequest request;
  request.Decode(packet);
  const game::field::Field* field = client.field();
  if (packet.failed() || field == nullptr) {
    return;
  }
  const auto unlock = [&client] {
    client.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
  };
  const auto now = std::chrono::steady_clock::now();
  if (now - client.last_character_info_request() <
      kCharacterInfoRequestInterval) {
    unlock();
    return;
  }
  client.set_last_character_info_request(now);
  if (!IsCharacterInfoField(*field) ||
      request.forced_pet_index < kNoForcedPet ||
      request.forced_pet_index > kLastPetSlot ||
      request.ui_state > kLastUiState) {
    util::LogWarn(
        "[{}] Character {} sent a character info request the client never "
        "sends (field {}, pet {}, state {})",
        server.name(), client.character_id(), field->field_id(),
        request.forced_pet_index, request.ui_state);
    unlock();
    return;
  }
  const user::User* target = field->user_pool().Find(request.character_id);
  if (target == nullptr) {
    if (request.has_name &&
        game::constants::IsStarPlanetField(field->field_id()) &&
        world::friends::IsStarFriendName(request.name)) {
      client.socket().SendPacket(
          net::packets::wvs_context::LoadStarFriendInfoFail(
              request.character_id, request.name));
    } else {
      unlock();
    }
    return;
  }
  if (game::constants::IsStarPlanetField(field->field_id())) {
    client.socket().SendPacket(
        net::packets::star_planet::StarPlanetCharacterInfo(
            target->character_data(), request.has_name, true,
            util::NowUnixMillis()));
    return;
  }
  client.socket().SendPacket(net::packets::character_info::CharacterInfo(
      target->character_data(), target->account_id(),
      target->guild().guild_membership().mark.guild_name,
      target->guild().guild_membership().alliance_name, request));
}

}  // namespace lonems::server
