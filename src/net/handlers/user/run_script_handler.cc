#include <cstdint>
#include <expected>
#include <string_view>
#include <utility>

#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/user/user_packet.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/star_planet/user_star_planet.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

namespace spc = game::constants;

// Pom Pom, Star Planet Gift Giver: pays the EXP coupon of the gauge
constexpr int32_t kExpGaugeSpeakerNpc = 1540100;

void SendRunScriptNotice(const user::User& user, const std::string_view text) {
  user.socket().SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem, text));
}

void TransferStarPlanet(ChannelServer& server, user::User& user,
                        const spc::StarPlanetTransferDirection direction) {
  const game::field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  if (direction == spc::StarPlanetTransferDirection::kToStarPlanet) {
    const std::expected<game::field::TransferTarget, std::string_view> target =
        user.star_planet().EnterStarPlanet(false);
    if (!target) {
      util::LogInfo("[StarPlanet] {} entry refused: {}", user.character_id(),
                    target.error());
      SendRunScriptNotice(user, target.error());
      return;
    }
    server.field_manager().TransferUser(user, *target,
                                        game::field::FieldClock::now());
    return;
  }
  const int32_t field_id = field->field_id();
  if ((!spc::IsStarPlanetField(field_id) &&
       !spc::IsStarPlanetWaitingAndGatewayField(field_id)) ||
      spc::IsStarPlanetGameField(field_id) || user.dead()) {
    util::LogInfo("[StarPlanet] {} leave from field {} refused",
                  user.character_id(), field_id);
    SendRunScriptNotice(user, "You cannot return to Maple World from here.");
    return;
  }
  server.field_manager().TransferUser(user,
                                      user.star_planet().LeaveStarPlanet(),
                                      game::field::FieldClock::now());
}

}  // namespace

// CUIStatusBar::OnButtonClicked 0x12FFA00: u16 selector, then its fields
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserRunScript) {
  const auto selector =
      static_cast<spc::UserRunScriptSelector>(packet.Decode2());
  if (selector != spc::UserRunScriptSelector::kStarPlanetTransfer &&
      selector != spc::UserRunScriptSelector::kStarPlanetExpGauge) {
    util::LogDebug("[{}] {} CP 576 selector {} not handled", server.name(),
                   client.character_id(), std::to_underlying(selector));
    return;
  }
  static_cast<void>(packet.Decode4());
  if (packet.failed()) {
    client.socket().Close();
    return;
  }
  switch (selector) {
    case spc::UserRunScriptSelector::kStarPlanetTransfer: {
      const auto direction =
          static_cast<spc::StarPlanetTransferDirection>(packet.Decode1());
      if (packet.failed() ||
          (direction != spc::StarPlanetTransferDirection::kToStarPlanet &&
           direction != spc::StarPlanetTransferDirection::kToMapleWorld)) {
        client.socket().Close();
        return;
      }
      TransferStarPlanet(server, client, direction);
      return;
    }
    case spc::UserRunScriptSelector::kStarPlanetExpGauge:
      if (!RunNamedNpcScript(server, client, spc::kStarPlanetExpGaugeScript,
                             kExpGaugeSpeakerNpc)) {
        util::LogInfo("[StarPlanet] {} EXP gauge talk did not start",
                      client.character_id());
      }
      return;
  }
}

// CUserLocal::UpdateGoToStarPlanet 0x1493EC0
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kSetGoToShineCityWaitField) {
  TransferStarPlanet(server, client,
                     spc::StarPlanetTransferDirection::kToStarPlanet);
}

}  // namespace lonems::server
