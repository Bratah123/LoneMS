#ifndef LONEMS_SERVER_CHANNEL_SERVER_H_
#define LONEMS_SERVER_CHANNEL_SERVER_H_

#include <asio/io_context.hpp>
#include <cstdint>

#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"

namespace lonems::server {

class ChannelServer : public net::PacketHandler {
 public:
  ChannelServer(net::IoContextPool& network_pool, net::IoContextPool& game_pool,
                uint8_t world_id, uint8_t channel_id);

  void Start();

  void OnConnect(net::ClientSocket& socket) override;
  void OnPacket(net::ClientSocket& socket, net::InPacket& packet) override;
  void OnClose(net::ClientSocket& socket) override;

  [[nodiscard]] uint8_t world_id() const { return world_id_; }
  [[nodiscard]] uint8_t channel_id() const { return channel_id_; }

 private:
  uint8_t world_id_;
  uint8_t channel_id_;
  asio::io_context& game_context_;
  net::TcpServer tcp_server_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_SERVER_H_
