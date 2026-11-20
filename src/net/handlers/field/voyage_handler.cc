#include <chrono>
#include <cstdint>
#include <utility>

#include "game/field/voyage/voyage.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/field/field_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

// CUIActionBar::DoActiveEvent 0xDAA860 sends 1 after its exitMsg prompt
constexpr uint32_t kVoyageActionBarExitMode = 1;

}  // namespace

// CVoyageField_SendCommerciOutRequest0 0x84B980 and its siblings: u8 request
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kCommerciOutRequest) {
  const uint8_t request = packet.Decode1();
  if (packet.failed() || packet.remaining() != 0 ||
      request > std::to_underlying(game::field::CommerciOutRequest::kDismiss)) {
    util::LogInfo("[Voyage] {} sent a malformed CP 808", client.character_id());
    return;
  }
  const auto kind = static_cast<game::field::CommerciOutRequest>(request);
  const bool sailing = game::field::IsInVoyage(client);
  game::field::OnCommerciOutRequest(client, kind);
  if (kind != game::field::CommerciOutRequest::kCashShop || !sailing) {
    return;
  }
  const TransferChannelResult result =
      server.MigrateToCashShop(client, std::chrono::steady_clock::now());
  if (result == TransferChannelResult::kMigrated) {
    return;
  }
  util::LogInfo("[Voyage] {} left the deck but the cash shop refused",
                client.character_id());
  client.socket().SendPacket(net::packets::field::TransferChannelReqIgnored(
      net::packets::field::TransferChannelReqIgnoredCode::
          kCannotEnterCashShop));
}

// CUserLocal::SendActionBarRequest 0x1533500
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kActionBarRequest) {
  const uint32_t mode = packet.Decode4();
  const auto action_bar = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogInfo("[Voyage] {} sent a malformed CP 409", client.character_id());
    return;
  }
  if (mode != kVoyageActionBarExitMode) {
    util::LogInfo("[Voyage] {} sent CP 409 mode {} for bar {}, not handled",
                  client.character_id(), mode, action_bar);
    return;
  }
  if (!game::field::OnVoyageActionBarExit(client, action_bar)) {
    util::LogInfo("[Voyage] {} asked to leave bar {}, not its voyage bar",
                  client.character_id(), action_bar);
  }
}

}  // namespace lonems::server
