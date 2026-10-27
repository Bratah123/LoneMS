#include "server/login_server.h"

#include <cstdint>
#include <memory>
#include <span>

#include "db/database.h"
#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/login_client.h"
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
      tcp_server_("LoginServer", network_pool, game_context_, kLoginPort, *this,
                  net::SocketOptions{.idle_timeout = kIdleTimeout,
                                     .alive_interval = kAliveInterval,
                                     .log_packets = kLogPackets}) {}

void LoginServer::Start() {
  net::PacketHandlerRegistry<LoginServer>::Instance().LogRegistrations(
      tcp_server_.name());
  tcp_server_.Start();
}

bool LoginServer::TryClaimAccount(const uint32_t account_id) {
  return online_accounts_.insert(account_id).second;
}

void LoginServer::ReleaseAccount(const uint32_t account_id) {
  online_accounts_.erase(account_id);
}

void LoginServer::OnConnect(net::ClientSocket& socket) {
  clients_.Attach(socket,
                  std::make_shared<LoginClient>(socket.shared_from_this()));
  util::LogInfo("[{}] {} connected.", tcp_server_.name(), socket.address());
}

void LoginServer::OnPacket(net::ClientSocket& socket, net::InPacket& packet) {
  net::DispatchPacket(*this, tcp_server_.name(), socket, packet);
}

void LoginServer::OnClose(net::ClientSocket& socket) {
  if (const auto client = clients_.Detach(socket)) {
    if (const account::Account* account = client->account()) {
      ReleaseAccount(account->id());
    }
  }
  util::LogInfo("[{}] {} disconnected.", tcp_server_.name(), socket.address());
}

}  // namespace lonems::server
