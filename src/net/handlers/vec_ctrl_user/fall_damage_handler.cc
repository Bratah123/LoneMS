#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CVecCtrlUser::SendFallDamage 0x14945C0: the HP came in CP 111. No reply
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserFallDamage) {
  if (packet.remaining() != 0) {
    util::LogWarn("[{}] {} sent fall damage with a body", server.name(),
                  client.character_id());
  }
}

}  // namespace lonems::server
