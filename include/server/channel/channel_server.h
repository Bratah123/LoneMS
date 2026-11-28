#ifndef LONEMS_SERVER_CHANNEL_CHANNEL_SERVER_H_
#define LONEMS_SERVER_CHANNEL_CHANNEL_SERVER_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "game/mini_room/shop/shop_scanner.h"
#include "game/star_planet/star_planet_fwd.h"
#include "net/asio_fwd.h"
#include "server/data_library_fwd.h"
#include "user/user_fwd.h"
#include "util/function_ref.h"

namespace lonems::db {
class Database;
}  // namespace lonems::db

namespace lonems::game::alba {
class AlbaRewardTable;
}  // namespace lonems::game::alba

namespace lonems::game::evolving {
class EvolvingEntry;
}  // namespace lonems::game::evolving

namespace lonems::game::field {
class FieldManager;
}  // namespace lonems::game::field

namespace lonems::game::gachapon {
class GachaponInfo;
}  // namespace lonems::game::gachapon

namespace lonems::game::shop {
class ShopInfo;
}  // namespace lonems::game::shop

namespace lonems::net {
class ClientSocket;
class IoContextPool;
class OutPacket;
}  // namespace lonems::net

namespace lonems::script {
struct ScriptSnapshot;
}  // namespace lonems::script

namespace lonems::world {
class Channel;
class World;
}  // namespace lonems::world

namespace lonems::world::dojang {
class DojangRankingService;
}  // namespace lonems::world::dojang

namespace lonems::world::friends {
struct FriendCharacter;
class FriendService;
struct StarFriendPresence;
}  // namespace lonems::world::friends

namespace lonems::world::guild {
struct GuildCharacter;
class GuildService;
}  // namespace lonems::world::guild

namespace lonems::world::party {
struct PartyCharacter;
class PartyService;
}  // namespace lonems::world::party

namespace lonems::world::star_planet {
struct StarPlanetMemberReport;
class StarPlanetService;
}  // namespace lonems::world::star_planet

namespace lonems::world::tower_rank {
class TowerRankService;
}  // namespace lonems::world::tower_rank

namespace lonems::server {

struct AlbaRewardLibraryTraits;
class AccountSessions;
struct ChatCharacter;
class ChatServer;
class MigrationRegistry;
struct MigrationTarget;
struct MigrationTicket;
class ScriptReloader;
struct ScriptTrampoline;
class StarPlanetMatching;
class SquadRegistry;
class StarPlanetWorldEvents;
class WaitQueue;

// Where an in-field character of this world is, read on its own channel
struct UserLocation {
  uint32_t character_id = 0;
  uint32_t account_id = 0;
  uint8_t channel_id = 0;
  int32_t field_id = 0;
  bool instanced = false;
};

using LocateUserDone = std::function<void(std::optional<UserLocation>)>;

enum class TransferChannelResult : uint8_t {
  kMigrated,
  kRefused,
  kThrottled,
};

class ChannelServer {
 public:
  using Client = user::User;

  ChannelServer(net::IoContextPool& network_pool, net::IoContextPool& game_pool,
                const world::World& world, const world::Channel& channel,
                AccountSessions& sessions, MigrationRegistry& migrations,
                db::Database& database,
                world::party::PartyService& party_service,
                std::shared_ptr<const script::ScriptSnapshot> scripts);
  ~ChannelServer();
  ChannelServer(const ChannelServer&) = delete;
  ChannelServer& operator=(const ChannelServer&) = delete;
  ChannelServer(ChannelServer&&) = delete;
  ChannelServer& operator=(ChannelServer&&) = delete;

  void Start();
  void StopNetwork();
  // Saves and releases every user, stops the tick, returns the user count
  size_t Shutdown();
  // Snapshots oldest dirty in-field users up to AutoSaveSweepLimit
  size_t RunAutoSave(std::chrono::steady_clock::time_point now);
  size_t RunAutoSave(std::chrono::steady_clock::time_point now,
                     std::chrono::steady_clock::duration min_age);

  [[nodiscard]] const world::World& world() const { return world_; }
  [[nodiscard]] const world::Channel& channel() const { return channel_; }
  [[nodiscard]] const std::string& name() const;
  [[nodiscard]] asio::io_context& game_context() { return game_context_; }
  [[nodiscard]] MigrationRegistry& migrations() { return migrations_; }
  [[nodiscard]] AccountSessions& sessions() { return sessions_; }
  [[nodiscard]] game::field::FieldManager& field_manager() {
    return *field_manager_;
  }
  [[nodiscard]] std::shared_ptr<ScriptTrampoline>& script_trampoline() {
    return script_trampoline_;
  }
  [[nodiscard]] MigrationTarget migration_target() const;
  [[nodiscard]] world::party::PartyService& party_service() {
    return party_service_;
  }
  [[nodiscard]] WaitQueue& wait_queue();
  [[nodiscard]] SquadRegistry& squad_registry();
  [[nodiscard]] StarPlanetMatching& star_planet_matching();
  [[nodiscard]] StarPlanetWorldEvents& star_planet_world_events();
  [[nodiscard]] const StarPlanetWorldEvents& star_planet_world_events() const;
  [[nodiscard]] game::evolving::EvolvingEntry& evolving_entry();
  // What the party service knows about a user of this channel
  [[nodiscard]] world::party::PartyCharacter MakePartyCharacter(
      const user::User& user) const;
  [[nodiscard]] user::User* FindUser(uint32_t character_id) const;
  void ForEachUser(util::FunctionRef<void(user::User&)> visit) const;
  // Walks the channel's users, so only for rate limited requests
  [[nodiscard]] user::User* FindUserByName(std::string_view name) const;
  // Asks every channel of the world. done runs once, on this game context
  void LocateUser(std::string name, LocateUserDone done);
  // nullptr when guilds are off for this channel
  [[nodiscard]] world::guild::GuildService* guild_service() const {
    return guild_service_;
  }
  // Before Start. Without it the channel has no guilds
  void set_guild_service(world::guild::GuildService& service);
  void set_dojang_service(world::dojang::DojangRankingService& service);
  void set_tower_rank_service(world::tower_rank::TowerRankService& service);
  void OnTowerRankRequested(const user::User& user);
  // nullptr when the tower board is off for this channel
  [[nodiscard]] world::tower_rank::TowerRankService* tower_rank_service()
      const {
    return tower_rank_service_;
  }
  [[nodiscard]] world::guild::GuildCharacter MakeGuildCharacter(
      const user::User& user) const;
  // nullptr when friends are off for this channel
  [[nodiscard]] world::friends::FriendService* friend_service() const {
    return friend_service_;
  }
  // Before Start. Without it the channel has no friend lists
  void set_friend_service(world::friends::FriendService& service);
  [[nodiscard]] world::friends::FriendCharacter MakeFriendCharacter(
      const user::User& user) const;
  [[nodiscard]] static world::friends::StarFriendPresence
  MakeStarFriendPresence(const user::User& user);
  // Before Start. Without it no chat login names this channel's users
  void set_chat_server(ChatServer& chat) { chat_server_ = &chat; }
  [[nodiscard]] ChatCharacter MakeChatCharacter(const user::User& user);
  // Before Start. Every channel server of this world, this one included
  void set_world_channels(std::vector<ChannelServer*> channels);
  // On the game thread: every in-field user of this channel
  void BroadcastToChannel(const net::OutPacket& packet) const;
  // Posts the packet to every channel of the world, this one included
  void BroadcastToWorld(net::OutPacket packet) const;
  // Broadcasts to the world at start, now when start has passed
  void BroadcastToWorldAt(net::OutPacket packet,
                          std::chrono::steady_clock::time_point start);

  // The shop snapshot new shop sessions open with, and its reloader
  [[nodiscard]] const std::shared_ptr<const game::shop::ShopInfo>& shops()
      const {
    return shops_;
  }
  [[nodiscard]] ShopLibrary* shop_library() const { return shop_library_; }
  // Before Start. Takes the current snapshot and every reload after it
  void set_shop_library(ShopLibrary& library);
  [[nodiscard]] const std::shared_ptr<const game::gachapon::GachaponInfo>&
  gachapon() const {
    return gachapon_;
  }
  [[nodiscard]] GachaponLibrary* gachapon_library() const {
    return gachapon_library_;
  }
  // Only before Start
  void set_gachapon_library(GachaponLibrary& library);
  // The Star Planet rules of the current reload
  [[nodiscard]] const std::shared_ptr<const game::star_planet::StarPlanetData>&
  star_planet_data() const {
    return star_planet_data_;
  }
  [[nodiscard]] StarPlanetLibrary* star_planet_library() const {
    return star_planet_library_;
  }
  // Only before Start
  void set_star_planet_library(StarPlanetLibrary& library);
  // The last published board, null until the service published one
  [[nodiscard]] const game::star_planet::StarPlanetBoardPtr& star_planet_board()
      const {
    return star_planet_board_;
  }
  // nullptr when Star Planet has no service on this channel
  [[nodiscard]] world::star_planet::StarPlanetService* star_planet_service()
      const {
    return star_planet_service_;
  }
  // Before Start
  void set_star_planet_service(world::star_planet::StarPlanetService& service);
  [[nodiscard]] RewardLibrary* reward_library() const {
    return reward_library_;
  }
  // Before Start. Every field rolls from the current snapshot and its reloads
  void set_reward_library(RewardLibrary& library);
  [[nodiscard]] const std::shared_ptr<const game::alba::AlbaRewardTable>&
  alba_rewards() const {
    return alba_rewards_;
  }
  [[nodiscard]] DataLibrary<AlbaRewardLibraryTraits>* alba_reward_library()
      const {
    return alba_reward_library_;
  }
  void set_alba_reward_library(DataLibrary<AlbaRewardLibraryTraits>& library);
  [[nodiscard]] FieldDataLibrary* field_data_library() const {
    return field_data_library_;
  }
  // Before Start. Fields place NPCs from the snapshot, live on every reload
  void set_field_data_library(FieldDataLibrary& library);
  [[nodiscard]] CashShopLibrary* cash_shop_library() const {
    return cash_shop_library_;
  }
  void set_cash_shop_library(CashShopLibrary& library) {
    cash_shop_library_ = &library;
  }
  [[nodiscard]] ScriptReloader* script_reloader() const {
    return script_reloader_;
  }
  void set_script_reloader(ScriptReloader& reloader);
  [[nodiscard]] db::Database& database() { return database_; }

  // Builds the User from a loaded ticket and puts it in its field
  void EnterGame(const std::shared_ptr<net::ClientSocket>& socket,
                 MigrationTicket ticket);

  user::User& AttachUser(net::ClientSocket& socket,
                         std::shared_ptr<user::User> user);

  // Channel change or cash shop. The caller fills target, key and machine id
  [[nodiscard]] bool MigrateUser(user::User& user, MigrationTicket ticket);
  // kMigrated has sent MigrateCommand. No field keeps the user's field
  [[nodiscard]] TransferChannelResult TransferChannel(
      user::User& user, uint8_t channel_id,
      std::chrono::steady_clock::time_point now,
      std::optional<int32_t> field_id = std::nullopt,
      std::optional<game::mini_room::ShopLink> shop_link = std::nullopt);
  // kMigrated has sent SetField or MigrateCommand
  [[nodiscard]] TransferChannelResult TransferFreeMarket(
      user::User& user, uint8_t channel_id, int32_t field_id,
      std::chrono::steady_clock::time_point now);
  // From a lobby to 340000012. kMigrated has sent SetField or MigrateCommand
  [[nodiscard]] TransferChannelResult TransferToHub(
      user::User& user, uint8_t channel_id,
      std::chrono::steady_clock::time_point now);
  // kMigrated has sent MigrateCommand to the cash shop port
  [[nodiscard]] TransferChannelResult MigrateToCashShop(
      user::User& user, std::chrono::steady_clock::time_point now);

 private:
  struct Impl;

  void PostStarPlanetBoard(game::star_planet::StarPlanetBoardPtr board);
  // Before the SetField: the board, the data and the missed round ends
  void PrepareStarPlanetEntry(user::User& user) const;
  void OnStarPlanetUserEnter(const user::User& user) const;
  void OnStarPlanetUserLeave(const user::User& user) const;
  void OnStarPlanetRecordChanged(const user::User& user);
  void OnStarPlanetPresenceChanged(const user::User& user);
  void ApplyStarPlanetBoard(game::star_planet::StarPlanetBoardPtr board);
  [[nodiscard]] static world::star_planet::StarPlanetMemberReport
  MakeStarPlanetReport(const user::User& user);

  const world::World& world_;
  const world::Channel& channel_;
  net::IoContextPool& game_pool_;
  asio::io_context& game_context_;
  AccountSessions& sessions_;
  MigrationRegistry& migrations_;
  db::Database& database_;
  world::party::PartyService& party_service_;
  std::shared_ptr<ScriptTrampoline> script_trampoline_;
  bool stopped_ = false;
  std::shared_ptr<const game::shop::ShopInfo> shops_;
  ShopLibrary* shop_library_ = nullptr;
  std::shared_ptr<const game::gachapon::GachaponInfo> gachapon_;
  GachaponLibrary* gachapon_library_ = nullptr;
  std::shared_ptr<const game::star_planet::StarPlanetData> star_planet_data_;
  StarPlanetLibrary* star_planet_library_ = nullptr;
  game::star_planet::StarPlanetBoardPtr star_planet_board_;
  world::star_planet::StarPlanetService* star_planet_service_ = nullptr;
  RewardLibrary* reward_library_ = nullptr;
  std::shared_ptr<const game::alba::AlbaRewardTable> alba_rewards_;
  DataLibrary<AlbaRewardLibraryTraits>* alba_reward_library_ = nullptr;
  FieldDataLibrary* field_data_library_ = nullptr;
  CashShopLibrary* cash_shop_library_ = nullptr;
  ScriptReloader* script_reloader_ = nullptr;
  world::guild::GuildService* guild_service_ = nullptr;
  world::dojang::DojangRankingService* dojang_service_ = nullptr;
  world::tower_rank::TowerRankService* tower_rank_service_ = nullptr;
  world::friends::FriendService* friend_service_ = nullptr;
  ChatServer* chat_server_ = nullptr;
  std::vector<ChannelServer*> world_channels_;
  std::unique_ptr<Impl> impl_;
  game::field::FieldManager* field_manager_ = nullptr;
};

void LogMalformed(const ChannelServer& server, const user::User& user,
                  std::string_view request);

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_CHANNEL_SERVER_H_
