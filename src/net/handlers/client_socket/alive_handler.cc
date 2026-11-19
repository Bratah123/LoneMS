#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/cash_shop/cash_shop_server.h"
#include "server/channel/channel_server.h"
#include "server/login/login_server.h"

namespace lonems::server {

LONEMS_SOCKET_PACKET_HANDLER(LoginServer,
                             opcode::Client::kResponseToCheckAliveAck) {}

LONEMS_SOCKET_PACKET_HANDLER(ChannelServer,
                             opcode::Client::kResponseToCheckAliveAck) {}

LONEMS_SOCKET_PACKET_HANDLER(CashShopServer,
                             opcode::Client::kResponseToCheckAliveAck) {}

}  // namespace lonems::server
