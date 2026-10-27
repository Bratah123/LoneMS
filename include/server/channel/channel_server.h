#ifndef LONEMS_SERVER_CHANNEL_CHANNEL_SERVER_H_
#define LONEMS_SERVER_CHANNEL_CHANNEL_SERVER_H_

#include <asio/io_context.hpp>
#include <cstdint>
#include <memory>

#include "db/database.h"
#include "game/field/field_manager.h"
#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "script/script_library.h"
#include "server/client_table.h"
#include "server/migration/account_sessions.h"
#include "server/migration/migration.h"
#include "user/user.h"
#include "world/channel.h"

namespace lonems::server {

class ChannelServer : public net::PacketHandler {
 public:
  using Client = user::User;

  ChannelServer(net::IoContextPool& network_pool, net::IoContextPool& game_pool,
                const world::Channel& channel, AccountSessions& sessions,
                MigrationRegistry& migrations, db::Database& database,
                std::shared_ptr<const script::ScriptSnapshot> scripts);

  void Start();
  // Saves and releases every user on the game context, then stops the tick.
  void Shutdown();

  void OnConnect(net::ClientSocket& socket) override;
  void OnPacket(net::ClientSocket& socket, net::InPacket& packet) override;
  void OnClose(net::ClientSocket& socket) override;

  [[nodiscard]] const world::Channel& channel() const { return channel_; }
  [[nodiscard]] const std::string& name() const { return tcp_server_.name(); }
  [[nodiscard]] asio::io_context& game_context() { return game_context_; }
  [[nodiscard]] MigrationRegistry& migrations() { return migrations_; }
  [[nodiscard]] game::field::FieldManager& field_manager() {
    return field_manager_;
  }
  [[nodiscard]] MigrationTarget migration_target() const;

  // Builds the User from a loaded ticket and puts it in its field.
  void EnterGame(const std::shared_ptr<net::ClientSocket>& socket,
                 MigrationTicket ticket);

  user::User& AttachUser(net::ClientSocket& socket,
                         std::shared_ptr<user::User> user);

 private:
  void LeaveGame(user::User& user);

  const world::Channel& channel_;
  asio::io_context& game_context_;
  AccountSessions& sessions_;
  MigrationRegistry& migrations_;
  db::Database& database_;
  game::field::FieldManager field_manager_;
  ClientTable<user::User> users_;
  net::TcpServer tcp_server_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_CHANNEL_SERVER_H_
