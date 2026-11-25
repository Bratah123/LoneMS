#ifndef LONEMS_SERVER_CHANNEL_CHANNEL_SERVER_H_
#define LONEMS_SERVER_CHANNEL_CHANNEL_SERVER_H_

#include <asio/io_context.hpp>
#include <asio/steady_timer.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "db/database.h"
#include "game/evolving/evolving_entry.h"
#include "game/field/field_manager.h"
#include "game/inventory/item_sn_allocator.h"
#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "script/script_library.h"
#include "server/cash_shop/cash_shop_library.h"
#include "server/channel/reward_box.h"
#include "server/channel/star_planet_matching.h"
#include "server/channel/star_planet_world_events.h"
#include "server/channel/wait_queue.h"
#include "server/chat/chat_server.h"
#include "server/client_table.h"
#include "server/field_data_library.h"
#include "server/gachapon_library.h"
#include "server/migration/account_sessions.h"
#include "server/migration/migration.h"
#include "server/reward_library.h"
#include "server/script_reloader.h"
#include "server/server_config.h"
#include "server/shop_library.h"
#include "server/star_planet_library.h"
#include "user/character_save.h"
#include "user/user_fwd.h"
#include "user/world_notifier.h"
#include "world/channel.h"
#include "world/dojang/dojang_ranking.h"
#include "world/friends/friend.h"
#include "world/friends/friend_service.h"
#include "world/guild/guild_service.h"
#include "world/party/party_service.h"
#include "world/star_planet/star_planet_service.h"
#include "world/tower_rank/tower_rank.h"
#include "world/world.h"

namespace lonems::server {

struct ScriptTrampoline;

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

class ChannelServer : public net::PacketHandler,
                      public world::party::PartyMailbox,
                      public world::guild::GuildMailbox,
                      public world::dojang::DojangRankingMailbox,
                      public world::friends::FriendMailbox,
                      public world::tower_rank::TowerRankMailbox,
                      public world::star_planet::StarPlanetMailbox,
                      public ChatHome,
                      public user::WorldNotifier {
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
  // Saves and releases every user, stops the tick, returns the user count
  size_t Shutdown();
  // Snapshots oldest dirty in-field users up to AutoSaveSweepLimit
  size_t RunAutoSave(
      std::chrono::steady_clock::time_point now,
      std::chrono::steady_clock::duration min_age = kAutoSaveInterval);

  void OnConnect(net::ClientSocket& socket) override;
  void OnPacket(net::ClientSocket& socket, net::InPacket& packet) override;
  void OnClose(net::ClientSocket& socket) override;
  void Post(world::party::PartyDelivery delivery) override;
  void Post(world::guild::GuildDelivery delivery) override;
  void Post(world::friends::FriendDelivery delivery) override;
  void Post(world::friends::FriendFind find) override;
  void OnLevelOrJobChanged(const user::User& user) override;
  void OnExpGained(const user::User& user, int64_t exp) override;
  void OnGuildDisbandRequested(const user::User& user) override;
  void OnGuildCapacityRequested(
      const user::User& user,
      std::shared_ptr<user::CharacterSnapshot> snapshot) override;
  void OnGuildNameChangeRequested(const user::User& user,
                                  std::string name) override;
  void OnGuildRankingRequested(const user::User& user) override;
  void OnDojangRankingRequested(const user::User& user) override;
  void OnDojangClear(const user::User& user, uint32_t seconds,
                     int64_t cleared_at) override;
  void OnDojangWeekReset() override;
  bool OnStarPlanetMatchingRequested(user::User& user,
                                     int32_t game_id) override;
  StarPlanetWorldEvents* FindStarPlanetWorldEvents() override {
    return &star_planet_world_events_;
  }
  void PostDojangRanking(
      uint32_t character_id,
      std::vector<world::dojang::DojangRanker> rows) override;
  void PostDojangWeekResult(uint32_t character_id, int32_t week,
                            uint32_t place) override;
  void PostDojangNotice(std::string text) override;
  void OnTowerRunReported(const user::User& user, int32_t floor,
                          uint32_t seconds) override;
  void OnTowerRankRequested(const user::User& user) override;
  void OnTowerWorldFirst(const user::User& user,
                         world::tower_rank::TowerWorldFirst kind) override;
  void OnTowerRankReset() override;
  void PostTowerRanking(uint32_t character_id, net::OutPacket top,
                        net::OutPacket friends) override;
  void PostTowerWorldFirst(uint32_t character_id,
                           world::tower_rank::TowerWorldFirst kind) override;
  void PostTowerRankNotice(std::string text) override;
  void PostStarPlanetBoard(
      game::star_planet::StarPlanetBoardPtr board) override;
  void OnStarPlanetRecordChanged(const user::User& user) override;
  void OnStarPlanetPresenceChanged(const user::User& user) override;
  void OnAllianceCreateRequested(
      const user::User& user, uint32_t partner_id, std::string name,
      std::shared_ptr<user::CharacterSnapshot> snapshot) override;
  void OnAllianceCapacityRequested(
      const user::User& user,
      std::shared_ptr<user::CharacterSnapshot> snapshot) override;
  void OnAllianceNameChangeRequested(const user::User& user,
                                     std::string name) override;
  void OnAllianceNoticeRequested(const user::User& user,
                                 std::string notice) override;
  void OnAllianceDestroyRequested(const user::User& user) override;
  void OnTownPortalChanged(const user::User& user,
                           const world::party::TownPortal& portal) override;
  void OnTownPortalRemoved(const user::User& user,
                           const game::field::FieldKey& field,
                           game::field::TownPortalRemoveType remove) override;
  void CheckChatLine(ChatLineCheck check) override;
  void OnAntiMacroEnded(const user::User& user, uint32_t requester_id,
                        game::anti_macro::AntiMacroEnd end) override;

  [[nodiscard]] const world::World& world() const { return world_; }
  [[nodiscard]] const world::Channel& channel() const { return channel_; }
  [[nodiscard]] const std::string& name() const { return tcp_server_.name(); }
  [[nodiscard]] asio::io_context& game_context() { return game_context_; }
  [[nodiscard]] MigrationRegistry& migrations() { return migrations_; }
  [[nodiscard]] AccountSessions& sessions() { return sessions_; }
  [[nodiscard]] game::field::FieldManager& field_manager() {
    return field_manager_;
  }
  [[nodiscard]] std::shared_ptr<ScriptTrampoline>& script_trampoline() {
    return script_trampoline_;
  }
  [[nodiscard]] MigrationTarget migration_target() const;
  [[nodiscard]] world::party::PartyService& party_service() {
    return party_service_;
  }
  [[nodiscard]] WaitQueue& wait_queue() { return wait_queue_; }
  [[nodiscard]] StarPlanetMatching& star_planet_matching() {
    return star_planet_matching_;
  }
  [[nodiscard]] StarPlanetWorldEvents& star_planet_world_events() {
    return star_planet_world_events_;
  }
  [[nodiscard]] const StarPlanetWorldEvents& star_planet_world_events() const {
    return star_planet_world_events_;
  }
  [[nodiscard]] game::evolving::EvolvingEntry& evolving_entry() {
    return evolving_entry_;
  }
  // What the party service knows about a user of this channel
  [[nodiscard]] world::party::PartyCharacter MakePartyCharacter(
      const user::User& user) const;
  [[nodiscard]] user::User* FindUser(uint32_t character_id) const;
  template <typename Visit>
  void ForEachUser(const Visit& visit) const {
    users_.ForEach(visit);
  }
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
  void set_world_channels(std::vector<ChannelServer*> channels) {
    world_channels_ = std::move(channels);
  }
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
  // CP 86. kMigrated has sent MigrateCommand. No field keeps the user's field
  [[nodiscard]] TransferChannelResult TransferChannel(
      user::User& user, uint8_t channel_id,
      std::chrono::steady_clock::time_point now,
      std::optional<int32_t> field_id = std::nullopt,
      std::optional<game::mini_room::ShopLink> shop_link = std::nullopt);
  // CP 394. kMigrated has sent SetField or MigrateCommand
  [[nodiscard]] TransferChannelResult TransferFreeMarket(
      user::User& user, uint8_t channel_id, int32_t field_id,
      std::chrono::steady_clock::time_point now);
  // From a lobby to 340000012. kMigrated has sent SetField or MigrateCommand
  [[nodiscard]] TransferChannelResult TransferToHub(
      user::User& user, uint8_t channel_id,
      std::chrono::steady_clock::time_point now);
  // CP 90. kMigrated has sent MigrateCommand to the cash shop port
  [[nodiscard]] TransferChannelResult MigrateToCashShop(
      user::User& user, std::chrono::steady_clock::time_point now);

 private:
  void ScheduleAutoSave(
      std::chrono::steady_clock::duration delay = kAutoSaveSweepInterval,
      size_t remaining = 0);
  size_t AutoSaveNow(std::chrono::steady_clock::time_point now,
                     std::chrono::steady_clock::duration min_age,
                     size_t max_count = 0,
                     std::chrono::milliseconds budget = {});
  void LeaveGame(user::User& user);
  void Deliver(const world::party::PartyDelivery& delivery);
  void Deliver(const world::guild::GuildDelivery& delivery);
  // The service stored the debt. Pays it once while the same user is here
  void PayGuildRefund(user::User& user,
                      const world::guild::GuildDelivery& delivery);
  // On My Way and the summon answers: the user goes to the mate's spot
  void MoveToGuildMate(user::User& user, uint32_t mate_id);
  void FlushGuildCommitment(user::User& user) const;
  // AccountSessions::CloseEverywhere, on this game context
  void CloseAccount(uint32_t account_id);
  // Before the SetField: the board, the data and the missed round ends
  void PrepareStarPlanetEntry(user::User& user) const;
  void OnStarPlanetUserEnter(const user::User& user) const;
  void OnStarPlanetUserLeave(const user::User& user) const;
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
  game::field::FieldManager field_manager_;
  std::shared_ptr<ScriptTrampoline> script_trampoline_;
  std::shared_ptr<game::inventory::ItemSnAllocator> item_sn_allocator_;
  ChannelRewardBoxGiver reward_box_giver_{*this};
  asio::steady_timer auto_save_timer_;
  WaitQueue wait_queue_{*this};
  StarPlanetMatching star_planet_matching_{*this};
  StarPlanetWorldEvents star_planet_world_events_{*this};
  game::evolving::EvolvingEntry evolving_entry_{*this};
  ClientTable<user::User> users_;
  std::unordered_map<uint32_t, user::User*> users_by_character_;
  std::vector<user::User*> auto_save_candidates_;
  bool stopped_ = false;
  std::shared_ptr<const game::shop::ShopInfo> shops_ =
      std::make_shared<const game::shop::ShopInfo>();
  ShopLibrary* shop_library_ = nullptr;
  std::shared_ptr<const game::gachapon::GachaponInfo> gachapon_ =
      std::make_shared<const game::gachapon::GachaponInfo>();
  GachaponLibrary* gachapon_library_ = nullptr;
  std::shared_ptr<const game::star_planet::StarPlanetData> star_planet_data_ =
      std::make_shared<const game::star_planet::StarPlanetData>(
          game::star_planet::DefaultStarPlanetData());
  StarPlanetLibrary* star_planet_library_ = nullptr;
  game::star_planet::StarPlanetBoardPtr star_planet_board_;
  world::star_planet::StarPlanetService* star_planet_service_ = nullptr;
  RewardLibrary* reward_library_ = nullptr;
  FieldDataLibrary* field_data_library_ = nullptr;
  CashShopLibrary* cash_shop_library_ = nullptr;
  ScriptReloader* script_reloader_ = nullptr;
  world::guild::GuildService* guild_service_ = nullptr;
  world::dojang::DojangRankingService* dojang_service_ = nullptr;
  world::tower_rank::TowerRankService* tower_rank_service_ = nullptr;
  world::friends::FriendService* friend_service_ = nullptr;
  ChatServer* chat_server_ = nullptr;
  std::vector<ChannelServer*> world_channels_;
  net::TcpServer tcp_server_;
};

void LogMalformed(const ChannelServer& server, const user::User& user,
                  std::string_view request);

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_CHANNEL_SERVER_H_
