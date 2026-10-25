#ifndef LONEMS_SERVER_LOGIN_SERVER_H_
#define LONEMS_SERVER_LOGIN_SERVER_H_

#include <asio/io_context.hpp>
#include <cstdint>
#include <span>
#include <unordered_set>

#include "db/database.h"
#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "server/client_table.h"
#include "server/login_client.h"
#include "world/world.h"

namespace lonems::server {

class LoginServer : public net::PacketHandler {
 public:
  using Client = LoginClient;

  LoginServer(net::IoContextPool& network_pool, net::IoContextPool& game_pool,
              db::Database& database, std::span<const world::World> worlds);

  void Start();

  [[nodiscard]] db::Database& database() { return database_; }
  [[nodiscard]] asio::io_context& game_context() { return game_context_; }
  [[nodiscard]] std::span<const world::World> worlds() const { return worlds_; }

  [[nodiscard]] bool TryClaimAccount(uint32_t account_id);
  void ReleaseAccount(uint32_t account_id);

  void OnConnect(net::ClientSocket& socket) override;
  void OnPacket(net::ClientSocket& socket, net::InPacket& packet) override;
  void OnClose(net::ClientSocket& socket) override;

 private:
  asio::io_context& game_context_;
  db::Database& database_;
  std::span<const world::World> worlds_;
  ClientTable<LoginClient> clients_;
  std::unordered_set<uint32_t> online_accounts_;
  net::TcpServer tcp_server_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_LOGIN_SERVER_H_
