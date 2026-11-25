#ifndef LONEMS_SERVER_CASH_SHOP_CASH_SHOP_SERVER_H_
#define LONEMS_SERVER_CASH_SHOP_CASH_SHOP_SERVER_H_

#include <asio/io_context.hpp>
#include <asio/steady_timer.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

#include "db/database.h"
#include "game/cash_shop/cash_shop.h"
#include "game/inventory/item_sn_allocator.h"
#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "net/packets/cash_shop/cash_shop_packet.h"
#include "net/tcp_server.h"
#include "server/cash_shop/cash_shop_library.h"
#include "server/chat/chat_server.h"
#include "server/client_table.h"
#include "server/migration/account_sessions.h"
#include "server/migration/migration.h"
#include "server/server_config.h"
#include "user/user_fwd.h"
#include "world/friends/friend_service.h"
#include "world/guild/guild_service.h"
#include "world/party/party_service.h"
#include "world/world.h"

namespace lonems::server {

// A slot purchase's cost. Sn 0 means the balance button, no commodity
struct CountPurchasePrice {
  int32_t price = 0;
  int32_t commodity_sn = 0;
};

enum class CashShopRequestKind : uint8_t {
  kPlain,
  // Its transaction saves the character, so leaving must not
  kLockerMove,
};

// CP 85 while a request waits, run after it
struct CashShopQueuedLeave {};
// A close while a request waits. Holds the detached user until it lands
struct CashShopQueuedClose {
  std::shared_ptr<user::User> user;
};

// A CP 821 waiting for the database. The client sends one at a time
struct CashShopRequest {
  CashShopRequestKind kind = CashShopRequestKind::kPlain;
  std::variant<std::monostate, CashShopQueuedLeave, CashShopQueuedClose> queued;
};

struct CashShopLoading {};
struct CashShopIdle {};
using CashShopPhase =
    std::variant<CashShopLoading, CashShopIdle, CashShopRequest>;

// What the shop keeps per user besides the User: the account's locker
struct CashShopSession {
  CashShopPhase phase;
  uint8_t return_channel_id = 0;
  std::vector<game::cash_shop::CashLockerItem> locker;
  net::packets::cash_shop::LockerCounts counts;
  // The window state of cash_shop_favorites, cash_shop_cart_items and
  // cash_shop_likes, written back on every change
  std::vector<int32_t> favorites;
  std::vector<int32_t> cart;
  std::vector<int32_t> likes;

  [[nodiscard]] bool loaded() const {
    return !std::holds_alternative<CashShopLoading>(phase);
  }
  [[nodiscard]] CashShopRequest* request() {
    return std::get_if<CashShopRequest>(&phase);
  }
  [[nodiscard]] const CashShopRequest* request() const {
    return std::get_if<CashShopRequest>(&phase);
  }
  [[nodiscard]] bool request_pending() const { return request() != nullptr; }
  [[nodiscard]] bool moving_locker() const {
    return request() != nullptr &&
           request()->kind == CashShopRequestKind::kLockerMove;
  }
  [[nodiscard]] bool closing() const {
    return request() != nullptr &&
           std::holds_alternative<CashShopQueuedClose>(request()->queued);
  }
  // A leave or close waits for the request
  [[nodiscard]] bool leaving() const {
    return request() != nullptr &&
           !std::holds_alternative<std::monostate>(request()->queued);
  }
  void BeginRequest(const CashShopRequestKind kind) {
    phase = CashShopRequest{.kind = kind, .queued = std::monostate{}};
  }

  [[nodiscard]] game::cash_shop::CashShopViewer Viewer(
      const game::cash_shop::CashShopLikeCounts& like_counts) const {
    return {
        .favorites = favorites, .likes = likes, .like_counts = &like_counts};
  }
};

class CashShopServer : public net::PacketHandler {
 public:
  using Client = user::User;

  CashShopServer(net::IoContextPool& network_pool,
                 net::IoContextPool& game_pool,
                 std::span<const world::World> worlds,
                 AccountSessions& sessions, MigrationRegistry& migrations,
                 db::Database& database, world::party::PartyServices& parties,
                 CashShopLibrary& library, uint16_t port);

  void Start();
  void StopNetwork();
  // Saves and releases every user on the game context, returns how many
  size_t Shutdown();
  // Snapshots oldest dirty cash shop users up to AutoSaveSweepLimit
  size_t RunAutoSave(
      std::chrono::steady_clock::time_point now,
      std::chrono::steady_clock::duration min_age = kAutoSaveInterval);

  void OnConnect(net::ClientSocket& socket) override;
  void OnPacket(net::ClientSocket& socket, net::InPacket& packet) override;
  void OnClose(net::ClientSocket& socket) override;

  [[nodiscard]] const std::string& name() const { return tcp_server_.name(); }
  [[nodiscard]] asio::io_context& game_context() { return game_context_; }
  [[nodiscard]] MigrationRegistry& migrations() { return migrations_; }
  [[nodiscard]] db::Database& database() { return database_; }
  // Before Start. Without it a user leaving the shop is not seen by guilds
  void set_guild_services(world::guild::GuildServices& guilds) {
    guilds_ = &guilds;
  }
  void set_friend_services(world::friends::FriendServices& friends) {
    friends_ = &friends;
  }
  // Before Start. Without it a chat login cannot name a user in the shop
  void set_chat_server(ChatServer& chat) { chat_server_ = &chat; }
  [[nodiscard]] const game::cash_shop::CashShopInfo& catalog() const {
    return *catalog_;
  }
  // The shop of the world the MigrateIn names, if this process hosts it
  [[nodiscard]] std::optional<MigrationTarget> migration_target(
      const MigrateInRequest& request) const;
  [[nodiscard]] CashShopSession* FindSession(const user::User& user);

  // Builds the User from a loaded ticket, then loads the account's locker
  void EnterCashShop(const std::shared_ptr<net::ClientSocket>& socket,
                     MigrationTicket ticket);
  // CP 85: back to the channel the user came from
  void LeaveCashShop(user::User& user);

  // CP 820: applies pending charges, answers LP 1106
  void QueryCash(user::User& user);
  // CP 821. Each answers exactly one LP 1107
  void Buy(user::User& user,
           const net::packets::cash_shop::BuyRequest& request);
  void IncSlotCount(
      user::User& user,
      const net::packets::cash_shop::IncSlotCountRequest& request);
  void IncAllSlotCount(
      user::User& user,
      const net::packets::cash_shop::CommodityCountRequest& request);
  void IncTrunkCount(
      user::User& user,
      const net::packets::cash_shop::IncTrunkCountRequest& request);
  void IncCharSlotCount(
      user::User& user,
      const net::packets::cash_shop::CommodityCountRequest& request);
  void EnableEquipSlotExt(
      user::User& user,
      const net::packets::cash_shop::CommodityCountRequest& request);
  void MoveLtoS(user::User& user,
                const net::packets::cash_shop::MoveLtoSRequest& request);
  void MoveStoL(user::User& user,
                const net::packets::cash_shop::MoveStoLRequest& request);
  void SetWish(user::User& user,
               const net::packets::cash_shop::WishList& wishes);
  // CP 827. Answers LP 1131, never touches the CP 821 request flag
  void OpenCategory(user::User& user, int32_t idx);
  void OpenFavorites(user::User& user);
  void Search(user::User& user, std::span<const int32_t> item_ids);
  void SetFavorite(user::User& user, int32_t sn, bool add);
  // CP 827 0x66 on exit: the cart replaces the stored one
  void SaveCart(user::User& user, std::span<const int32_t> sns);
  // CP 827 0x69 / 0x6A. The client expects no answer
  void SetLike(user::User& user, int32_t sn, bool like);

 private:
  [[nodiscard]] const world::World* FindWorld(uint8_t world_id) const;
  [[nodiscard]] world::party::PartyService* FindParty(
      const user::User& user) const;
  void OnAccountLoaded(user::User& user,
                       const db::CashShopAccountRows& account);
  // Puts the character back in a channel. False when no channel takes it
  [[nodiscard]] bool SendBack(user::User& user);
  void LeaveGame(user::User& user);
  // Ends the request, then runs a leave or close that waited on it
  void FinishRequest(user::User& user, CashShopSession& session);
  // Answers the refusal itself when the balance or the serials fall short
  [[nodiscard]] std::optional<db::CashPurchaseRow> BeginCountPurchase(
      const user::User& user, db::CashCurrency currency,
      const CountPurchasePrice& price,
      net::packets::cash_shop::CashItemResultType failed);
  // Debits and writes the count, then apply answers on the game thread
  template <typename Work, typename Apply>
  void RunCountPurchase(user::User& user, CashShopSession& session,
                        uint32_t shard_key, const db::CashPurchaseRow& purchase,
                        net::packets::cash_shop::CashItemResultType failed,
                        Work work, Apply apply);
  static void SendLockerAndWish(const user::User& user,
                                const CashShopSession& session);
  // LP 1130: the tree, the Home lists and an empty cart, Home last
  void SendWindow(const user::User& user, const CashShopSession& session) const;
  void LoadLikeCounts();
  void ScheduleAutoSave();
  size_t AutoSaveNow(std::chrono::steady_clock::time_point now,
                     std::chrono::steady_clock::duration min_age);

  std::span<const world::World> worlds_;
  net::IoContextPool& game_pool_;
  asio::io_context& game_context_;
  AccountSessions& sessions_;
  MigrationRegistry& migrations_;
  db::Database& database_;
  world::party::PartyServices& parties_;
  world::guild::GuildServices* guilds_ = nullptr;
  world::friends::FriendServices* friends_ = nullptr;
  ChatServer* chat_server_ = nullptr;
  CashShopLibrary& library_;
  std::shared_ptr<const game::cash_shop::CashShopInfo> catalog_;
  std::shared_ptr<game::inventory::ItemSnAllocator> item_sn_allocator_;
  asio::steady_timer auto_save_timer_;
  ClientTable<user::User> users_;
  std::unordered_map<uint32_t, CashShopSession> sessions_by_character_;
  game::cash_shop::CashShopLikeCounts like_counts_;
  bool stopped_ = false;
  net::TcpServer tcp_server_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CASH_SHOP_CASH_SHOP_SERVER_H_
