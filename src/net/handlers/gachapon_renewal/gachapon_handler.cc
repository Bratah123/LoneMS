#include <chrono>
#include <cstdint>
#include <optional>
#include <utility>

#include "game/field/field.h"
#include "game/gachapon/gachapon.h"
#include "game/inventory/inventory.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/broadcast_packet.h"
#include "server/channel/channel_server.h"
#include "user/inventory/user_shop.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "util/time.h"

namespace lonems::server {

namespace {

using game::gachapon::GachaponRequest;
using game::gachapon::GachaponTab;

void DrawGachaponRequest(const ChannelServer& server, user::User& user,
                         const int32_t ticket_id) {
  util::Rng* rng = user.field() != nullptr ? user.field()->rng() : nullptr;
  if (rng == nullptr) {
    game::gachapon::CancelGachapon(user);
    return;
  }
  const std::optional<game::gachapon::GachaponAnnouncement> announcement =
      game::gachapon::DrawGachapon(user, ticket_id, util::NowUnixMillis(),
                                   std::chrono::steady_clock::now(), *rng);
  if (announcement) {
    server.BroadcastToWorld(net::packets::wvs_context::GachaponBroadcast(
        user.character_data().character_stat().character_name,
        announcement->ticket_id, announcement->prize));
  }
}

// CWvsContext::SendGachaponOpenRequest 0x1675120 sets no flag to answer
void OpenRemoteGachapon(const ChannelServer& server, user::User& user) {
  if (user.Busy({user::UserActivity::kConversation})) {
    user.socket().SendPacket(net::packets::user::UserChatMsg(
        net::packets::user::ChatLogType::kSystem,
        "You cannot use the Remote Gachapon Ticket during a conversation."));
    return;
  }
  if (game::inventory::GetSlotItemCount(
          user.character_data(),
          game::gachapon::GachaponTicket(GachaponTab::kRemote)) < 1) {
    util::LogDebug("[Gachapon] {} holds no Remote Gachapon Ticket",
                   user.character_id());
    return;
  }
  std::ignore =
      user.shop().OpenGachapon(server.gachapon(), GachaponTab::kRemote);
}

}  // namespace

// CUIGachaponRenewal_SendDrawRequest 0xF84F10 and its CP 138 siblings
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGachaponRequest) {
  const uint8_t mode = packet.Decode1();
  if (packet.failed()) {
    return;
  }
  switch (static_cast<GachaponRequest>(mode)) {
    case GachaponRequest::kDraw: {
      const auto ticket_id = static_cast<int32_t>(packet.Decode4());
      if (packet.failed()) {
        break;
      }
      DrawGachaponRequest(server, client, ticket_id);
      return;
    }
    case GachaponRequest::kCancel:
      game::gachapon::CancelGachapon(client);
      return;
    case GachaponRequest::kOpen:
      OpenRemoteGachapon(server, client);
      return;
  }
  util::LogWarn("[Gachapon] {} sent a bad CP 138 (mode {}, {} bytes)",
                client.character_id(), mode, packet.remaining());
}

}  // namespace lonems::server
