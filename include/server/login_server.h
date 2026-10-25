#ifndef LONEMS_SERVER_LOGIN_SERVER_H_
#define LONEMS_SERVER_LOGIN_SERVER_H_

#include <asio/io_context.hpp>
#include <span>
#include <vector>

#include "db/database.h"
#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "world/world_information.h"

namespace lonems::server {

class LoginServer : public net::PacketHandler {
 public:
  LoginServer(net::IoContextPool& network_pool, net::IoContextPool& game_pool,
              db::Database& database);

  void Start();

  [[nodiscard]] db::Database& database() { return database_; }
  [[nodiscard]] asio::io_context& game_context() { return game_context_; }
  [[nodiscard]] std::span<const world::WorldInformation> worlds() const {
    return worlds_;
  }

  void OnConnect(net::ClientSocket& socket) override;
  void OnPacket(net::ClientSocket& socket, net::InPacket& packet) override;
  void OnClose(net::ClientSocket& socket) override;

 private:
  asio::io_context& game_context_;
  db::Database& database_;
  std::vector<world::WorldInformation> worlds_;
  net::TcpServer tcp_server_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_LOGIN_SERVER_H_
