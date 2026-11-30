#include <cstdint>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/channel/mini_room/shop/entrusted_shop.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CWvsContext::SendEntrustedShopCheckRequest 0x1700560
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserEntrustedShopRequest) {
  std::ignore = packet.Decode1();
  const uint32_t position = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0 ||
      position > static_cast<uint32_t>(INT16_MAX)) {
    util::LogDebug("[MiniRoom] {} sent a bad CP 140", client.character_id());
    return;
  }
  CheckEntrustedShop(server, client, static_cast<int16_t>(position));
}

// CWvsContext::SendRemoteShopOpenRequest 0x16DAEC0
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserRemoteShopOpenRequest) {
  const auto position = static_cast<int16_t>(packet.Decode2());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogDebug("[MiniRoom] {} sent a bad CP 135", client.character_id());
    return;
  }
  OpenRemoteShop(server, client, position);
}

}  // namespace lonems::server
