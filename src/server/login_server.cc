#include "server/login_server.h"

#include <cstdint>

#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "server/server_config.h"
#include "util/log.h"

namespace lonems::server {

LoginServer::LoginServer(net::IoContextPool& network_pool,
                         net::IoContextPool& game_pool)
    : game_context_(game_pool.Next()),
      tcp_server_("LoginServer", network_pool, game_context_, kLoginPort, *this) {}

void LoginServer::Start() { tcp_server_.Start(); }

void LoginServer::OnConnect(net::ClientSocket& socket) {
  util::LogInfo("[{}] {} connected.", tcp_server_.name(), socket.address());
}

void LoginServer::OnPacket(net::ClientSocket& socket, net::InPacket& packet) {
  const uint16_t opcode = packet.Decode2();
  switch (static_cast<net::ClientOpcode>(opcode)) {
    default:
      net::LogUnhandledPacket(tcp_server_.name(), socket, opcode, packet);
      break;
  }
}

void LoginServer::OnClose(net::ClientSocket& socket) {
  util::LogInfo("[{}] {} disconnected.", tcp_server_.name(), socket.address());
}

}  // namespace lonems::server
