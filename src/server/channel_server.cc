#include "server/channel_server.h"

#include <cstdint>
#include <format>

#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/server_config.h"
#include "util/log.h"

namespace lonems::server {

LONEMS_PACKET_HANDLER(ChannelServer, kAliveAck) {}

ChannelServer::ChannelServer(net::IoContextPool& network_pool,
                             net::IoContextPool& game_pool, uint8_t world_id,
                             uint8_t channel_id)
    : world_id_(world_id),
      channel_id_(channel_id),
      game_context_(game_pool.Next()),
      tcp_server_(std::format("ChannelServer {}-{}", world_id, channel_id + 1),
                  network_pool, game_context_,
                  ChannelPort(world_id, channel_id), *this) {}

void ChannelServer::Start() {
  if (world_id_ == 0 && channel_id_ == 0) {
    net::PacketHandlerRegistry<ChannelServer>::Instance().LogRegistrations(
        "ChannelServer");
  }
  tcp_server_.Start();
}

void ChannelServer::OnConnect(net::ClientSocket& socket) {
  util::LogInfo("[{}] {} connected.", tcp_server_.name(), socket.address());
}

void ChannelServer::OnPacket(net::ClientSocket& socket, net::InPacket& packet) {
  net::DispatchPacket(*this, tcp_server_.name(), socket, packet);
}

void ChannelServer::OnClose(net::ClientSocket& socket) {
  util::LogInfo("[{}] {} disconnected.", tcp_server_.name(), socket.address());
}

}  // namespace lonems::server
