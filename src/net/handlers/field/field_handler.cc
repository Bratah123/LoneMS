#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"

namespace lonems::server {

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFishingInfo) {}

}  // namespace lonems::server
