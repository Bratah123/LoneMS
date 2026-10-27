#include "server/channel_server.h"

#include <cstddef>
#include <format>
#include <memory>
#include <utility>

#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/server_config.h"
#include "user/user.h"
#include "util/log.h"
#include "world/channel.h"

namespace lonems::server {

ChannelServer::ChannelServer(net::IoContextPool& network_pool,
                             net::IoContextPool& game_pool,
                             const world::Channel& channel)
    : channel_(channel),
      game_context_(game_pool.Next()),
      tcp_server_(std::format("ChannelServer {}", channel.name()), network_pool,
                  game_context_, channel.port(), *this,
                  net::SocketOptions{.idle_timeout = kIdleTimeout,
                                     .alive_interval = kAliveInterval,
                                     .log_packets = kLogPackets}) {}

void ChannelServer::Start() {
  if (channel_.world_id() == kWorlds.front() && channel_.channel_id() == 0) {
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

user::User& ChannelServer::AttachUser(net::ClientSocket& socket,
                                      std::shared_ptr<user::User> user) {
  const size_t attached_before = users_.size();
  user::User& attached = users_.Attach(socket, std::move(user));
  if (users_.size() > attached_before) {
    channel_.AddUser();
  }
  return attached;
}

void ChannelServer::OnClose(net::ClientSocket& socket) {
  if (users_.Detach(socket) != nullptr) {
    channel_.RemoveUser();
  }
  util::LogInfo("[{}] {} disconnected.", tcp_server_.name(), socket.address());
}

}  // namespace lonems::server
