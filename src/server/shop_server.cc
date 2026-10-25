#include "server/shop_server.h"

#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/server_config.h"
#include "util/log.h"

namespace lonems::server {

LONEMS_PACKET_HANDLER(ShopServer, kAliveAck) {}

ShopServer::ShopServer(net::IoContextPool& network_pool,
                       net::IoContextPool& game_pool)
    : game_context_(game_pool.Next()),
      tcp_server_("ShopServer", network_pool, game_context_, kShopPort, *this) {
}

void ShopServer::Start() {
  net::PacketHandlerRegistry<ShopServer>::Instance().LogRegistrations(
      tcp_server_.name());
  tcp_server_.Start();
}

void ShopServer::OnConnect(net::ClientSocket& socket) {
  util::LogInfo("[{}] {} connected.", tcp_server_.name(), socket.address());
}

void ShopServer::OnPacket(net::ClientSocket& socket, net::InPacket& packet) {
  net::DispatchPacket(*this, tcp_server_.name(), socket, packet);
}

void ShopServer::OnClose(net::ClientSocket& socket) {
  util::LogInfo("[{}] {} disconnected.", tcp_server_.name(), socket.address());
}

}  // namespace lonems::server
