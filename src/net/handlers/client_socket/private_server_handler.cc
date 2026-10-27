#include <cstdint>

#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/client_socket/client_socket_packet.h"
#include "server/cash_shop/cash_shop_server.h"
#include "server/channel/channel_server.h"
#include "server/login/login_server.h"

namespace lonems::server {

namespace {

void OnPrivateServerPacket(net::ClientSocket& socket, net::InPacket& packet) {
  const uint32_t request = packet.Decode4();
  if (packet.failed()) {
    return;
  }
  socket.SendPacket(net::packets::client_socket::PrivateServerAuth(request));
}

}  // namespace

LONEMS_SOCKET_PACKET_HANDLER(LoginServer,
                             opcode::Client::kPrivateServerPacket) {
  OnPrivateServerPacket(socket, packet);
}

LONEMS_SOCKET_PACKET_HANDLER(ChannelServer,
                             opcode::Client::kPrivateServerPacket) {
  OnPrivateServerPacket(socket, packet);
}

LONEMS_SOCKET_PACKET_HANDLER(CashShopServer,
                             opcode::Client::kPrivateServerPacket) {
  OnPrivateServerPacket(socket, packet);
}

}  // namespace lonems::server
