#ifndef LONEMS_SERVER_CHANNEL_SERVER_H_
#define LONEMS_SERVER_CHANNEL_SERVER_H_

#include <asio/io_context.hpp>
#include <cstdint>
#include <memory>

#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "server/client_table.h"
#include "user/user.h"
#include "world/channel.h"

namespace lonems::server {

class ChannelServer : public net::PacketHandler {
 public:
  using Client = user::User;

  ChannelServer(net::IoContextPool& network_pool, net::IoContextPool& game_pool,
                const world::Channel& channel);

  void Start();

  void OnConnect(net::ClientSocket& socket) override;
  void OnPacket(net::ClientSocket& socket, net::InPacket& packet) override;
  void OnClose(net::ClientSocket& socket) override;

  [[nodiscard]] const world::Channel& channel() const { return channel_; }

  user::User& AttachUser(net::ClientSocket& socket,
                         std::shared_ptr<user::User> user);

 private:
  const world::Channel& channel_;
  asio::io_context& game_context_;
  ClientTable<user::User> users_;
  net::TcpServer tcp_server_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_SERVER_H_
