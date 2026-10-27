#include <cstdint>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/cash_shop/cash_shop_server.h"
#include "server/channel/channel_server.h"
#include "user/user.h"

namespace lonems::server {

// CWvsContext::SendPartyInvitableSet 0x1723C30 sends bGameOpt_Party.
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kPartyInvitableSet) {
  const uint8_t invitable = packet.Decode1();
  if (packet.failed()) {
    return;
  }
  client.set_party_invitable(invitable != 0);
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kCancelInvitePartyMatch) {}

LONEMS_PACKET_HANDLER(CashShopServer, opcode::Client::kCancelInvitePartyMatch) {
}

}  // namespace lonems::server
