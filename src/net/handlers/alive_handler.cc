#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel_server.h"
#include "server/login_server.h"
#include "server/shop_server.h"

namespace lonems::server {

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kAliveAck) {}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kAliveAck) {}

LONEMS_PACKET_HANDLER(ShopServer, opcode::Client::kAliveAck) {}

}  // namespace lonems::server
