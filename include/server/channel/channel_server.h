#ifndef LONEMS_SERVER_CHANNEL_CHANNEL_SERVER_H_
#define LONEMS_SERVER_CHANNEL_CHANNEL_SERVER_H_

#include <asio/io_context.hpp>
#include <chrono>
#include <cstdint>
#include <memory>
#include <unordered_map>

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
#include "world/party/party_service.h"
#include "world/world.h"

namespace lonems::server {

enum class TransferChannelResult : uint8_t {
  kMigrated,
  kRefused,
  kThrottled,
};

class ChannelServer : public net::PacketHandler,
                      public world::party::PartyMailbox {
 public:
  using Client = user::User;

  ChannelServer(net::IoContextPool& network_pool, net::IoContextPool& game_pool,
                const world::World& world, const world::Channel& channel,
                AccountSessions& sessions, MigrationRegistry& migrations,
                db::Database& database,
                world::party::PartyService& party_service,
                std::shared_ptr<const script::ScriptSnapshot> scripts);

  void Start();
  void StopNetwork();
  // Saves and releases every user on the game context, then stops the tick
  void Shutdown();

  void OnConnect(net::ClientSocket& socket) override;
  void OnPacket(net::ClientSocket& socket, net::InPacket& packet) override;
  void OnClose(net::ClientSocket& socket) override;
  void Post(world::party::PartyDelivery delivery) override;

  [[nodiscard]] const world::Channel& channel() const { return channel_; }
  [[nodiscard]] const std::string& name() const { return tcp_server_.name(); }
  [[nodiscard]] asio::io_context& game_context() { return game_context_; }
  [[nodiscard]] MigrationRegistry& migrations() { return migrations_; }
  [[nodiscard]] game::field::FieldManager& field_manager() {
    return field_manager_;
  }
  [[nodiscard]] MigrationTarget migration_target() const;
  [[nodiscard]] world::party::PartyService& party_service() {
    return party_service_;
  }
  // What the party service knows about a user of this channel
  [[nodiscard]] world::party::PartyCharacter MakePartyCharacter(
      const user::User& user) const;
  [[nodiscard]] user::User* FindUser(uint32_t character_id) const;

  // Builds the User from a loaded ticket and puts it in its field
  void EnterGame(const std::shared_ptr<net::ClientSocket>& socket,
                 MigrationTicket ticket);

  user::User& AttachUser(net::ClientSocket& socket,
                         std::shared_ptr<user::User> user);

  // Channel change or cash shop. The caller fills target, key and machine id
  [[nodiscard]] bool MigrateUser(user::User& user, MigrationTicket ticket);
  // CP 86. kMigrated has sent MigrateCommand, the rest sent nothing
  [[nodiscard]] TransferChannelResult TransferChannel(
      user::User& user, uint8_t channel_id,
      std::chrono::steady_clock::time_point now);

 private:
  void LeaveGame(user::User& user);
  void Deliver(const world::party::PartyDelivery& delivery) const;

  const world::World& world_;
  const world::Channel& channel_;
  asio::io_context& game_context_;
  AccountSessions& sessions_;
  MigrationRegistry& migrations_;
  db::Database& database_;
  world::party::PartyService& party_service_;
  game::field::FieldManager field_manager_;
  ClientTable<user::User> users_;
  std::unordered_map<uint32_t, user::User*> users_by_character_;
  bool stopped_ = false;
  net::TcpServer tcp_server_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_CHANNEL_SERVER_H_
