#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"

namespace lonems::server {

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFishingInfo) {}

// UpdateObtacleAtom 0x7F8680 reports hits whose damage came as CP 111 -5
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kObtacleAtomCollision) {}

}  // namespace lonems::server
