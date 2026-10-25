#include "server/channel_server.h"

#include <cstdint>
#include <format>

#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "server/server_config.h"
#include "util/log.h"

namespace lonems::server {

ChannelServer::ChannelServer(net::IoContextPool& network_pool,
                             net::IoContextPool& game_pool, uint8_t world_id,
                             uint8_t channel_id)
    : world_id_(world_id),
      channel_id_(channel_id),
      game_context_(game_pool.Next()),
      tcp_server_(std::format("ChannelServer {}-{}", world_id, channel_id + 1),
                  network_pool, game_context_, ChannelPort(world_id, channel_id),
                  *this) {}

void ChannelServer::Start() { tcp_server_.Start(); }

void ChannelServer::OnConnect(net::ClientSocket& socket) {
  util::LogInfo("[{}] {} connected.", tcp_server_.name(), socket.address());
}

void ChannelServer::OnPacket(net::ClientSocket& socket, net::InPacket& packet) {
  const uint16_t opcode = packet.Decode2();
  switch (static_cast<net::ClientOpcode>(opcode)) {
    default:
      net::LogUnhandledPacket(tcp_server_.name(), socket, opcode, packet);
      break;
  }
}

void ChannelServer::OnClose(net::ClientSocket& socket) {
  util::LogInfo("[{}] {} disconnected.", tcp_server_.name(), socket.address());
}

}  // namespace lonems::server
