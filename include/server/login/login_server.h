#ifndef LONEMS_SERVER_LOGIN_LOGIN_SERVER_H_
#define LONEMS_SERVER_LOGIN_LOGIN_SERVER_H_

#include <asio/io_context.hpp>
#include <asio/steady_timer.hpp>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>

#include "db/database.h"
#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "net/tcp_server.h"
#include "server/alba_reward_library.h"
#include "server/client_table.h"
#include "server/login/login_client.h"
#include "server/migration/account_sessions.h"
#include "server/migration/migration.h"
#include "server/password_hasher.h"
#include "world/dojang/dojang_ranking.h"
#include "world/friends/friend_service.h"
#include "world/guild/guild_service.h"
#include "world/party/party_service.h"
#include "world/star_planet/star_planet_service.h"
#include "world/tower_rank/tower_rank.h"
#include "world/world.h"

namespace lonems::server {

class LoginServer : public net::PacketHandler {
 public:
  using Client = LoginClient;

  LoginServer(net::IoContextPool& network_pool, net::IoContextPool& game_pool,
              db::Database& database, PasswordHasher& password_hasher,
              std::span<const world::World> worlds, AccountSessions& sessions,
              MigrationRegistry& migrations,
              world::party::PartyServices& parties);

  void Start();
  void StopNetwork();
  // Cancels the sweep timer and closes remaining clients on the game context
  size_t Shutdown();

  [[nodiscard]] db::Database& database() { return database_; }
  [[nodiscard]] PasswordHasher& password_hasher() { return password_hasher_; }
  [[nodiscard]] asio::io_context& game_context() { return game_context_; }
  [[nodiscard]] std::span<const world::World> worlds() const { return worlds_; }

  [[nodiscard]] AccountSessions& sessions() { return sessions_; }
  [[nodiscard]] MigrationRegistry& migrations() { return migrations_; }
  [[nodiscard]] world::party::PartyServices& parties() { return parties_; }
  void set_dojang_services(world::dojang::DojangRankingServices& services) {
    dojang_ = &services;
  }
  [[nodiscard]] world::dojang::DojangRankingService* FindDojangService(
      uint8_t world_id) const {
    return dojang_ == nullptr ? nullptr : dojang_->Find(world_id);
  }
  void set_star_planet_services(
      world::star_planet::StarPlanetServices& services) {
    star_planet_ = &services;
  }
  [[nodiscard]] world::star_planet::StarPlanetService* FindStarPlanetService(
      uint8_t world_id) const {
    return star_planet_ == nullptr ? nullptr : star_planet_->Find(world_id);
  }
  void set_tower_rank_services(world::tower_rank::TowerRankServices& services) {
    tower_rank_ = &services;
  }
  [[nodiscard]] world::tower_rank::TowerRankService* FindTowerRankService(
      uint8_t world_id) const {
    return tower_rank_ == nullptr ? nullptr : tower_rank_->Find(world_id);
  }
  // Before Start. Without it a deleted character stays in its guild
  void set_guild_services(world::guild::GuildServices& guilds) {
    guilds_ = &guilds;
  }
  [[nodiscard]] world::guild::GuildService* FindGuildService(
      uint8_t world_id) const {
    return guilds_ == nullptr ? nullptr : guilds_->Find(world_id);
  }
  // Before Start. Without it a deleted character stays in online friend lists
  void set_friend_services(world::friends::FriendServices& friends) {
    friends_ = &friends;
  }
  [[nodiscard]] world::friends::FriendService* FindFriendService(
      uint8_t world_id) const {
    return friends_ == nullptr ? nullptr : friends_->Find(world_id);
  }
  void set_alba_reward_library(AlbaRewardLibrary& library);
  [[nodiscard]] const std::shared_ptr<const game::alba::AlbaRewardTable>&
  alba_rewards() const {
    return alba_rewards_;
  }

  // The session for the client's next login state, nullopt when in use
  [[nodiscard]] std::optional<SessionId> TryClaimAccount(uint32_t account_id);
  // A client holding a session releases it and goes back to LoginConnected
  void ReleaseAccount(LoginClient& client);

  void OnConnect(net::ClientSocket& socket) override;
  void OnPacket(net::ClientSocket& socket, net::InPacket& packet) override;
  void OnClose(net::ClientSocket& socket) override;

 private:
  net::IoContextPool& game_pool_;
  asio::io_context& game_context_;
  db::Database& database_;
  PasswordHasher& password_hasher_;
  std::span<const world::World> worlds_;
  AccountSessions& sessions_;
  MigrationRegistry& migrations_;
  world::party::PartyServices& parties_;
  world::dojang::DojangRankingServices* dojang_ = nullptr;
  world::star_planet::StarPlanetServices* star_planet_ = nullptr;
  world::tower_rank::TowerRankServices* tower_rank_ = nullptr;
  world::guild::GuildServices* guilds_ = nullptr;
  world::friends::FriendServices* friends_ = nullptr;
  std::shared_ptr<const game::alba::AlbaRewardTable> alba_rewards_;
  ClientTable<LoginClient> clients_;
  asio::steady_timer sweep_timer_;
  bool stopped_ = false;
  net::TcpServer tcp_server_;

  void ScheduleSweep();
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_LOGIN_LOGIN_SERVER_H_
