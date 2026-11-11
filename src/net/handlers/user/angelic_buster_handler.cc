#include "game/skill/nova/a_burster/a_burster.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"

namespace lonems::server {

// CUserLocal::SendSetOffPacketForTrinity 0x1493600 sends no body
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserRequestSetOffTrinity) {
  if (packet.failed() || packet.remaining() != 0) {
    return;
  }
  game::skill::OnRequestSetOffTrinity(client);
}

}  // namespace lonems::server
