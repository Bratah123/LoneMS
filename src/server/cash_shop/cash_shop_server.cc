#include "server/cash_shop/cash_shop_server.h"

#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/server_config.h"
#include "util/log.h"

namespace lonems::server {

CashShopServer::CashShopServer(net::IoContextPool& network_pool,
                               net::IoContextPool& game_pool)
    : game_context_(game_pool.Next()),
      tcp_server_(
          "CashShopServer", network_pool, game_context_, kCashShopPort, *this,
          net::SocketOptions{.idle_timeout = kIdleTimeout,
                             .alive_interval = kAliveInterval,
                             .log_packets = kLogPackets,
                             .log_quiet_packets = kLogMovementPackets}) {}

void CashShopServer::Start() {
  net::PacketHandlerRegistry<CashShopServer>::Instance().LogRegistrations(
      tcp_server_.name());
  tcp_server_.Start();
}

void CashShopServer::StopNetwork() { tcp_server_.Stop(); }

void CashShopServer::OnConnect(net::ClientSocket& socket) {
  util::LogInfo("[{}] {} connected.", tcp_server_.name(), socket.address());
}

void CashShopServer::OnPacket(net::ClientSocket& socket,
                              net::InPacket& packet) {
  net::DispatchPacket(*this, tcp_server_.name(), socket, packet);
}

void CashShopServer::OnClose(net::ClientSocket& socket) {
  users_.Detach(socket);
  util::LogInfo("[{}] {} disconnected.", tcp_server_.name(), socket.address());
}

}  // namespace lonems::server
