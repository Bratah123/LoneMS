#include "server/login_server.h"

#include <span>

#include "db/database.h"
#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/server_config.h"
#include "util/log.h"
#include "world/world.h"

namespace lonems::server {

LoginServer::LoginServer(net::IoContextPool& network_pool,
                         net::IoContextPool& game_pool, db::Database& database,
                         std::span<const world::World> worlds)
    : game_context_(game_pool.Next()),
      database_(database),
      worlds_(worlds),
      tcp_server_("LoginServer", network_pool, game_context_, kLoginPort,
                  *this) {}

void LoginServer::Start() {
  net::PacketHandlerRegistry<LoginServer>::Instance().LogRegistrations(
      tcp_server_.name());
  tcp_server_.Start();
}

void LoginServer::OnConnect(net::ClientSocket& socket) {
  util::LogInfo("[{}] {} connected.", tcp_server_.name(), socket.address());
}

void LoginServer::OnPacket(net::ClientSocket& socket, net::InPacket& packet) {
  net::DispatchPacket(*this, tcp_server_.name(), socket, packet);
}

void LoginServer::OnClose(net::ClientSocket& socket) {
  util::LogInfo("[{}] {} disconnected.", tcp_server_.name(), socket.address());
}

}  // namespace lonems::server
