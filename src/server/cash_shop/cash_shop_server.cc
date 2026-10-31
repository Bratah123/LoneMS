#include "server/cash_shop/cash_shop_server.h"

#include <algorithm>
#include <asio/error_code.hpp>
#include <asio/post.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <future>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "db/account_repository.h"
#include "db/cash_shop_repository.h"
#include "db/database.h"
#include "game/cash_shop/cash_shop.h"
#include "game/character/character_data.h"
#include "game/constants/trunk_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/cash_shop/cash_shop_packet.h"
#include "net/packets/client_socket/client_socket_packet.h"
#include "net/packets/stage/stage_packet.h"
#include "server/migration/account_sessions.h"
#include "server/migration/migration.h"
#include "server/server_config.h"
#include "server/server_settings.h"
#include "user/character_save.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "util/time.h"
#include "world/party/party_service.h"
#include "world/world.h"

namespace lonems::server {

namespace {

namespace cs = net::packets::cash_shop;
using game::cash_shop::CashItemFailReason;
using game::cash_shop::CashLockerItem;

constexpr int64_t kMillisPerDay = int64_t{24} * 60 * 60 * 1000;

// Splits a list into kAppend chunks ended by one kShow, as sub_6114C0 reads
template <typename Build>
void SendItemListChunks(const user::User& user,
                        const std::span<const uint32_t> items,
                        const Build& build) {
  constexpr size_t kChunk = game::cash_shop::kMaxCashShopListEntries;
  size_t sent = 0;
  while (items.size() - sent > kChunk) {
    user.socket().SendPacket(
        build(cs::CashShopListMode::kAppend, items.subspan(sent, kChunk)));
    sent += kChunk;
  }
  user.socket().SendPacket(
      build(cs::CashShopListMode::kShow, items.subspan(sent)));
}
// A purchase takes the locker row's SN and the purchase log's SN
constexpr size_t kSerialNumbersPerPurchase = 2;

[[nodiscard]] game::inventory::InventoryType TabOf(const int32_t item_id) {
  return game::item::GetInventoryType(item_id).value_or(
      game::inventory::InventoryType::kHeld);
}

[[nodiscard]] bool IsLockerTab(const uint8_t tab) {
  return tab >= static_cast<uint8_t>(game::inventory::InventoryType::kEquip) &&
         tab <= static_cast<uint8_t>(game::inventory::InventoryType::kCash);
}

[[nodiscard]] user::CharacterSnapshot TakeSnapshot(user::User& user) {
  return user.SnapshotCharacterData(std::chrono::steady_clock::now());
}

[[nodiscard]] cs::WishList MakeWishList(
    const game::character::CharacterData& character) {
  cs::WishList wishes{};
  for (const game::character::WishItem& wish : character.records().wish_items) {
    if (wish.slot < wishes.size()) {
      wishes.at(wish.slot) = wish.commodity_sn;
    }
  }
  return wishes;
}

}  // namespace

CashShopServer::CashShopServer(net::IoContextPool& network_pool,
                               net::IoContextPool& game_pool,
                               const std::span<const world::World> worlds,
                               AccountSessions& sessions,
                               MigrationRegistry& migrations,
                               db::Database& database,
                               world::party::PartyServices& parties,
                               CashShopLibrary& library, const uint16_t port)
    : worlds_(worlds),
      game_pool_(game_pool),
      game_context_(game_pool.Next()),
      sessions_(sessions),
      migrations_(migrations),
      database_(database),
      parties_(parties),
      library_(library),
      catalog_(library.current()),
      item_sn_allocator_(std::make_shared<game::inventory::ItemSnAllocator>(
          &database, game_context_.get_executor())),
      auto_save_timer_(game_context_),
      tcp_server_(
          "CashShopServer", network_pool, game_context_, port, *this,
          net::SocketOptions{.idle_timeout = kIdleTimeout,
                             .alive_interval = kAliveInterval,
                             .log_packets = kLogPackets,
                             .log_quiet_packets = kLogMovementPackets}) {
  library_.Subscribe(
      game_context_,
      [this](std::shared_ptr<const game::cash_shop::CashShopInfo> catalog) {
        catalog_ = std::move(catalog);
      });
}

void CashShopServer::Start() {
  net::PacketHandlerRegistry<CashShopServer>::Instance().LogRegistrations(
      tcp_server_.name());
  tcp_server_.Start();
  asio::post(game_context_, [this] {
    item_sn_allocator_->Prefetch();
    ScheduleAutoSave();
  });
  LoadLikeCounts();
}

void CashShopServer::LoadLikeCounts() {
  database_.Run(
      0, game_context_.get_executor(),
      [](db::Connection& connection) {
        return db::LoadCashShopLikeCounts(connection);
      },
      [this](const db::Result<std::vector<db::CashShopLikeCount>>& counts) {
        if (!counts) {
          util::LogError("[{}] Cash shop like counts: {}", name(),
                         counts.error().message);
          return;
        }
        like_counts_.Assign(*counts);
      });
}

void CashShopServer::StopNetwork() { tcp_server_.Stop(); }

size_t CashShopServer::Shutdown() {
  const auto shutdown_now = [this] -> size_t {
    stopped_ = true;
    auto_save_timer_.cancel();
    size_t already_closing = 0;
    for (const auto& [character_id, session] : sessions_by_character_) {
      if (session.closing != nullptr) {
        ++already_closing;
      }
    }
    std::vector<std::shared_ptr<net::ClientSocket>> sockets;
    sockets.reserve(users_.size());
    users_.ForEach([&sockets](const user::User& user) {
      sockets.push_back(user.socket().shared_from_this());
    });
    for (const std::shared_ptr<net::ClientSocket>& socket : sockets) {
      try {
        OnClose(*socket);
      } catch (const std::exception& error) {
        util::LogError("[{}] Saving {} at shutdown threw: {}", name(),
                       socket->address(), error.what());
      } catch (...) {
        util::LogError("[{}] Saving {} at shutdown threw.", name(),
                       socket->address());
      }
      socket->Close();
    }
    return already_closing + sockets.size();
  };
  if (game_context_.get_executor().running_in_this_thread() ||
      !game_pool_.started() || game_context_.stopped()) {
    return shutdown_now();
  }
  std::promise<size_t> done;
  asio::post(game_context_,
             [&shutdown_now, &done] { done.set_value(shutdown_now()); });
  return done.get_future().get();
}

void CashShopServer::ScheduleAutoSave() {
  if (stopped_) {
    return;
  }
  auto_save_timer_.expires_after(kAutoSaveSweepInterval);
  auto_save_timer_.async_wait([this](const asio::error_code& error) {
    if (error || stopped_) {
      return;
    }
    AutoSaveNow(std::chrono::steady_clock::now(), kAutoSaveInterval);
    ScheduleAutoSave();
  });
}

size_t CashShopServer::RunAutoSave(
    const std::chrono::steady_clock::time_point now,
    const std::chrono::steady_clock::duration min_age) {
  if (game_context_.get_executor().running_in_this_thread() ||
      !game_pool_.started() || game_context_.stopped()) {
    return AutoSaveNow(now, min_age);
  }
  std::promise<size_t> done;
  asio::post(game_context_, [this, now, min_age, &done] {
    done.set_value(AutoSaveNow(now, min_age));
  });
  return done.get_future().get();
}

size_t CashShopServer::AutoSaveNow(
    const std::chrono::steady_clock::time_point now,
    const std::chrono::steady_clock::duration min_age) {
  if (stopped_) {
    return 0;
  }
  const size_t db_queued = database_.queued();
  if (db_queued >= kAutoSaveMaxDbQueue) {
    return 0;
  }
  std::vector<user::User*> candidates;
  users_.ForEach([&](user::User& user) {
    if (user.state() != user::UserState::kInCashShop || !user.dirty() ||
        user.in_flight_save_edit_seq() != 0) {
      return;
    }
    const CashShopSession* session = FindSession(user);
    if (session == nullptr || !session->loaded || session->closing != nullptr ||
        session->move_in_flight) {
      return;
    }
    if (min_age > std::chrono::steady_clock::duration::zero() &&
        (now < user.last_snapshot_at() ||
         now - user.last_snapshot_at() < min_age)) {
      return;
    }
    candidates.push_back(&user);
  });
  const size_t limit =
      AutoSaveSweepLimit(users_.size(), candidates.size(), db_queued);
  if (limit == 0) {
    return 0;
  }
  std::ranges::partial_sort(
      candidates, candidates.begin() + static_cast<ptrdiff_t>(limit),
      [](const user::User* a, const user::User* b) {
        return std::tuple(a->last_snapshot_at(), a->character_id()) <
               std::tuple(b->last_snapshot_at(), b->character_id());
      });
  for (size_t i = 0; i < limit; ++i) {
    user::User& user = *candidates[i];
    const uint64_t edit_seq = user.edit_seq();
    user.set_in_flight_save_edit_seq(edit_seq);
    user::SaveCharacter(
        database_, game_context_.get_executor(),
        user.SnapshotCharacterData(now),
        [weak = user.weak_from_this(), edit_seq](const bool committed) {
          const std::shared_ptr<user::User> locked = weak.lock();
          if (locked == nullptr) {
            return;
          }
          if (locked->in_flight_save_edit_seq() == edit_seq) {
            locked->set_in_flight_save_edit_seq(0);
          }
          if (committed) {
            locked->MarkSaved(edit_seq);
          }
        });
  }
  return limit;
}

std::optional<MigrationTarget> CashShopServer::migration_target(
    const MigrateInRequest& request) const {
  if (request.world_id < 0 ||
      FindWorld(static_cast<uint8_t>(request.world_id)) == nullptr) {
    return std::nullopt;
  }
  return MigrationTarget{
      .world_id = static_cast<world::WorldId>(request.world_id),
      .channel_id = 0,
      .cash_shop = true};
}

const world::World* CashShopServer::FindWorld(const uint8_t world_id) const {
  const auto found =
      std::ranges::find_if(worlds_, [world_id](const world::World& world) {
        return static_cast<uint8_t>(world.world_id()) == world_id;
      });
  return found == worlds_.end() ? nullptr : &*found;
}

world::party::PartyService* CashShopServer::FindParty(
    const user::User& user) const {
  return parties_.Find(user.character_data().world_id());
}

CashShopSession* CashShopServer::FindSession(const user::User& user) {
  const auto found = sessions_by_character_.find(user.character_id());
  return found == sessions_by_character_.end() ? nullptr : &found->second;
}

void CashShopServer::OnConnect(net::ClientSocket& socket) {
  util::LogInfo("[{}] {} connected.", tcp_server_.name(), socket.address());
}

void CashShopServer::OnPacket(net::ClientSocket& socket,
                              net::InPacket& packet) {
  if (const user::User* user = socket.context<user::User>(); user != nullptr) {
    if (user->state() != user::UserState::kInCashShop) {
      return;
    }
    if (const auto found = sessions_by_character_.find(user->character_id());
        found == sessions_by_character_.end() || !found->second.loaded) {
      return;
    }
  }
  net::DispatchPacket(*this, tcp_server_.name(), socket, packet);
}

void CashShopServer::EnterCashShop(
    const std::shared_ptr<net::ClientSocket>& socket, MigrationTicket ticket) {
  if (stopped_ || socket->handler_closed()) {
    socket->Close();
    migrations_.Abandon(std::move(ticket));
    return;
  }
  auto* load = std::get_if<CharacterLoad>(&ticket.load);
  if (load == nullptr || socket->context<user::User>() != nullptr) {
    util::LogError("[{}] Character {} could not be loaded.", name(),
                   ticket.character_id);
    socket->Close();
    migrations_.Abandon(std::move(ticket));
    return;
  }
  const bool carries_unsaved = ticket.carries_unsaved;
  auto user = std::make_shared<user::User>(
      socket, ticket.session, std::move(load->account),
      std::move(load->character), load->key_mapped,
      std::move(load->temporary_stats));
  user->set_carried_familiar_id(load->summoned_familiar_id);
  user->set_client_identity(ticket.identity);
  user->set_item_sn_allocator(item_sn_allocator_.get());
  user->set_state(user::UserState::kInCashShop);
  user::User& entered = users_.Attach(*socket, std::move(user));
  if (carries_unsaved) {
    entered.MarkDirty();
  }
  sessions_.Move(entered.account_id(), entered.session(),
                 AccountLocation::kCashShop);
  if (chat_server_ != nullptr) {
    chat_server_->OnUserEnter(
        ChatCharacter{.character_id = entered.character_id(),
                      .account_id = entered.account_id(),
                      .session = entered.session(),
                      .client_key = entered.client_identity().client_key,
                      .world_id = entered.character_data().world_id(),
                      .home = nullptr});
  }
  sessions_by_character_.insert_or_assign(
      entered.character_id(),
      CashShopSession{.loaded = false,
                      .request_pending = false,
                      .leave_requested = false,
                      .closing = nullptr,
                      .return_channel_id = ticket.return_channel_id,
                      .locker = {},
                      .counts = {},
                      .favorites = {},
                      .cart = {},
                      .likes = {}});

  const uint32_t account_id = entered.account_id();
  const uint8_t world_id = entered.character_data().world_id();
  database_.Run(
      account_id, game_context_.get_executor(),
      [account_id, world_id](db::Connection& connection) {
        return db::LoadCashShopAccount(connection, account_id, world_id,
                                       util::NowUnixMillis());
      },
      [this, weak = entered.weak_from_this()](
          const db::Result<db::CashShopAccountRows>& result) {
        net::RunForClient(name(), weak, [&](user::User& user) {
          if (user.state() != user::UserState::kInCashShop) {
            return;
          }
          if (!result) {
            util::LogError("[{}] Cash shop account of character {}: {}", name(),
                           user.character_id(), result.error().message);
            if (!SendBack(user)) {
              user.socket().Close();
            }
            return;
          }
          OnAccountLoaded(user, *result);
        });
      });
}

void CashShopServer::OnAccountLoaded(user::User& user,
                                     const db::CashShopAccountRows& account) {
  CashShopSession* session = FindSession(user);
  if (session == nullptr) {
    return;
  }
  user.mutable_account().set_cash_balance(account.balance);
  session->locker.clear();
  session->locker.reserve(account.locker.size());
  for (const db::CashLockerRow& row : account.locker) {
    if (std::optional<CashLockerItem> item = CashLockerItem::FromRow(row)) {
      session->locker.push_back(std::move(*item));
    } else {
      util::LogError("[{}] Locker row {} of account {} does not decode.",
                     name(), row.cash_item_sn, row.account_id);
    }
  }
  session->counts = cs::LockerCounts{
      .trunk_slot_count = account.trunk_slot_count,
      .character_slot_count = account.character_slots,
      .buy_character_count = static_cast<uint16_t>(account.buy_char_count),
      .character_count = static_cast<uint16_t>(account.character_count)};
  session->favorites = account.favorites;
  session->cart = account.cart;
  session->likes = account.likes;

  const net::OutPacket set_cash_shop =
      net::packets::stage::SetCashShop(user.character_data(), *catalog_);
  if (set_cash_shop.size() > net::kMaxPacketSize) {
    util::LogError(
        "[{}] SetCashShop of character {} is {} bytes, sending it back.",
        name(), user.character_id(), set_cash_shop.size());
    if (!SendBack(user)) {
      user.socket().Close();
    }
    return;
  }
  session->loaded = true;
  user.socket().SendPacket(set_cash_shop);
  SendLockerAndWish(user, *session);
  user.socket().SendPacket(cs::QueryCashResult(user.account().cash_balance()));
  SendWindow(user, *session);
  if (FindParty(user) == nullptr) {
    util::LogWarn("[{}] No party service for character {}.", name(),
                  user.character_id());
  }
  util::LogInfo("[{}] Character {} entered the cash shop.", name(),
                user.character_id());
}

void CashShopServer::SendLockerAndWish(const user::User& user,
                                       const CashShopSession& session) {
  user.socket().SendPacket(cs::LoadLockerDone(session.locker, session.counts));
  user.socket().SendPacket(
      cs::LoadWishDone(MakeWishList(user.character_data())));
}

void CashShopServer::SendWindow(const user::User& user,
                                const CashShopSession& session) const {
  using game::cash_shop::CashShopHomeList;
  const game::cash_shop::CashShopInfo& catalog = *catalog_;
  user.socket().SendPacket(cs::CashShopCategories(catalog.categories()));
  const auto send_list = [&](const cs::CashShopInfoType type,
                             const std::span<const uint32_t> items) {
    SendItemListChunks(user, items,
                       [&](const cs::CashShopListMode mode,
                           const std::span<const uint32_t> chunk) {
                         return cs::CashShopInfoList(
                             type, mode, catalog, chunk,
                             session.Viewer(like_counts_));
                       });
  };
  send_list(cs::CashShopInfoType::kTopSellers,
            catalog.GetHomeList(CashShopHomeList::kTopSellers));
  send_list(cs::CashShopInfoType::kSpecialItems,
            catalog.GetHomeList(CashShopHomeList::kSpecialItems));
  send_list(cs::CashShopInfoType::kFeaturedItems,
            catalog.GetHomeList(CashShopHomeList::kFeaturedItems));
  std::vector<uint32_t> cart;
  for (const int32_t sn : session.cart) {
    if (const game::cash_shop::Commodity* commodity = catalog.Find(sn);
        commodity != nullptr && game::cash_shop::IsWindowListable(*commodity)) {
      cart.push_back(
          static_cast<uint32_t>(commodity - catalog.commodities().data()));
    }
  }
  send_list(cs::CashShopInfoType::kCart, cart);
  send_list(cs::CashShopInfoType::kSpecialSale,
            catalog.GetHomeList(CashShopHomeList::kSpecialSale));
  send_list(cs::CashShopInfoType::kBanner,
            catalog.GetHomeList(CashShopHomeList::kBanner));
}

void CashShopServer::OpenCategory(user::User& user, const int32_t idx) {
  const CashShopSession* session = FindSession(user);
  if (session == nullptr || !session->loaded) {
    return;
  }
  const game::cash_shop::CashShopInfo& catalog = *catalog_;
  if (idx == game::cash_shop::kHomeCategoryIdx) {
    SendItemListChunks(
        user, catalog.GetHomeList(game::cash_shop::CashShopHomeList::kBanner),
        [&](const cs::CashShopListMode mode,
            const std::span<const uint32_t> chunk) {
          return cs::CashShopInfoList(cs::CashShopInfoType::kBanner, mode,
                                      catalog, chunk,
                                      session->Viewer(like_counts_));
        });
    return;
  }
  if (!catalog.HasCategory(idx)) {
    util::LogInfo("[{}] Character {} opened unknown category {}.", name(),
                  user.character_id(), idx);
    user.socket().SendPacket(cs::CashShopActionListFailed(
        cs::CashShopActionResultType::kCategoryItems,
        cs::CashShopListFailCode::kNoCategory));
    return;
  }
  SendItemListChunks(user, catalog.GetCategoryItems(idx),
                     [&](const cs::CashShopListMode mode,
                         const std::span<const uint32_t> chunk) {
                       return cs::CashShopActionList(
                           cs::CashShopActionResultType::kCategoryItems, mode,
                           catalog, chunk, session->Viewer(like_counts_));
                     });
}

void CashShopServer::OpenFavorites(user::User& user) {
  const CashShopSession* session = FindSession(user);
  if (session == nullptr || !session->loaded) {
    return;
  }
  const game::cash_shop::CashShopInfo& catalog = *catalog_;
  std::vector<uint32_t> items;
  for (const int32_t sn : session->favorites) {
    if (const game::cash_shop::Commodity* commodity = catalog.Find(sn)) {
      items.push_back(
          static_cast<uint32_t>(commodity - catalog.commodities().data()));
    }
  }
  SendItemListChunks(user, items,
                     [&](const cs::CashShopListMode mode,
                         const std::span<const uint32_t> chunk) {
                       return cs::CashShopActionList(
                           cs::CashShopActionResultType::kFavorites, mode,
                           catalog, chunk, session->Viewer(like_counts_));
                     });
}

void CashShopServer::Search(user::User& user,
                            const std::span<const int32_t> item_ids) {
  const CashShopSession* session = FindSession(user);
  if (session == nullptr || !session->loaded) {
    return;
  }
  const game::cash_shop::CashShopInfo& catalog = *catalog_;
  std::vector<uint32_t> items;
  const std::span<const game::cash_shop::Commodity> commodities =
      catalog.commodities();
  for (size_t i = 0; i < commodities.size(); ++i) {
    if (game::cash_shop::IsWindowListable(commodities[i]) &&
        std::ranges::contains(item_ids, commodities[i].item_id)) {
      items.push_back(static_cast<uint32_t>(i));
    }
  }
  if (items.empty()) {
    user.socket().SendPacket(cs::CashShopActionListFailed(
        cs::CashShopActionResultType::kSearchResult,
        cs::CashShopListFailCode::kNoSearchResults));
    return;
  }
  SendItemListChunks(user, items,
                     [&](const cs::CashShopListMode mode,
                         const std::span<const uint32_t> chunk) {
                       return cs::CashShopActionList(
                           cs::CashShopActionResultType::kSearchResult, mode,
                           catalog, chunk, session->Viewer(like_counts_));
                     });
}

void CashShopServer::SetFavorite(user::User& user, const int32_t sn,
                                 const bool add) {
  CashShopSession* session = FindSession(user);
  if (session == nullptr || !session->loaded) {
    return;
  }
  const cs::CashShopActionResultType type =
      add ? cs::CashShopActionResultType::kFavoriteAdded
          : cs::CashShopActionResultType::kFavoriteRemoved;
  const game::cash_shop::Commodity* commodity = catalog_->Find(sn);
  const auto found = std::ranges::find(session->favorites, sn);
  const bool held = found != session->favorites.end();
  if (commodity == nullptr || !game::cash_shop::IsWindowListable(*commodity) ||
      held == add) {
    user.socket().SendPacket(
        cs::FavoriteFailed(type, cs::FavoriteFailCode::kUnknown));
    return;
  }
  if (add && session->favorites.size() >= cs::kMaxCashShopFavorites) {
    user.socket().SendPacket(
        cs::FavoriteFailed(type, cs::FavoriteFailCode::kTooMany));
    return;
  }
  if (add) {
    session->favorites.push_back(sn);
  } else {
    session->favorites.erase(found);
  }
  database_.Run(user.account_id(),
                [account_id = user.account_id(),
                 world_id = user.character_data().world_id(), sn, add,
                 now = util::NowUnixMillis()](db::Connection& connection) {
                  return db::SetCashShopFavorite(connection, account_id,
                                                 world_id, sn, add, now);
                });
  user.socket().SendPacket(cs::FavoriteDone(type, sn));
}

void CashShopServer::SaveCart(user::User& user,
                              const std::span<const int32_t> sns) {
  CashShopSession* session = FindSession(user);
  if (session == nullptr || !session->loaded) {
    return;
  }
  std::vector<int32_t> cart;
  for (const int32_t sn : sns) {
    const game::cash_shop::Commodity* commodity = catalog_->Find(sn);
    if (commodity == nullptr ||
        !game::cash_shop::IsWindowListable(*commodity) ||
        cart.size() >= game::cash_shop::kMaxCashShopListEntries) {
      util::LogInfo("[{}] Character {} cart drops SN {}.", name(),
                    user.character_id(), sn);
      continue;
    }
    cart.push_back(sn);
  }
  if (cart == session->cart) {
    return;
  }
  session->cart = cart;
  database_.Run(
      user.account_id(), [account_id = user.account_id(),
                          world_id = user.character_data().world_id(),
                          cart = std::move(cart)](db::Connection& connection) {
        return db::SaveCashShopCart(connection, account_id, world_id, cart);
      });
}

void CashShopServer::SetLike(user::User& user, const int32_t sn,
                             const bool like) {
  CashShopSession* session = FindSession(user);
  if (session == nullptr || !session->loaded) {
    return;
  }
  const game::cash_shop::Commodity* commodity = catalog_->Find(sn);
  const auto found = std::ranges::find(session->likes, sn);
  const bool held = found != session->likes.end();
  if (commodity == nullptr || !game::cash_shop::IsWindowListable(*commodity) ||
      held == like) {
    util::LogInfo("[{}] Character {} like {} of SN {} refused.", name(),
                  user.character_id(), like, sn);
    return;
  }
  if (like) {
    session->likes.push_back(sn);
    like_counts_.Add(sn);
  } else {
    session->likes.erase(found);
    like_counts_.Remove(sn);
  }
  database_.Run(user.account_id(), [account_id = user.account_id(), sn,
                                    like](db::Connection& connection) {
    return db::SetCashShopLike(connection, account_id, sn, like);
  });
}

void CashShopServer::LeaveCashShop(user::User& user) {
  CashShopSession* session = FindSession(user);
  if (session == nullptr) {
    return;
  }
  if (session->request_pending) {
    session->leave_requested = true;
    return;
  }
  if (!SendBack(user)) {
    user.socket().Close();
  }
}

bool CashShopServer::SendBack(user::User& user) {
  const world::World* world = FindWorld(user.character_data().world_id());
  if (stopped_ || world == nullptr || world->channels().empty()) {
    return false;
  }
  const CashShopSession* session = FindSession(user);
  const world::Channel* channel =
      world->GetChannel(session != nullptr ? session->return_channel_id : 0);
  if (channel == nullptr) {
    channel = &world->channels().front();
  }
  MigrationTicket ticket;
  ticket.account_id = user.account_id();
  ticket.character_id = user.character_id();
  ticket.session = user.session();
  ticket.target = MigrationTarget{.world_id = channel->world_id(),
                                  .channel_id = channel->channel_id(),
                                  .cash_shop = false};
  ticket.identity = user.client_identity();
  ticket.expire_at = MigrationClock::now() + kMigrationTimeout;
  ticket.carries_unsaved = user.dirty();
  ticket.save_seq =
      user.dirty() ? user.mutable_character_data().TakeSaveSeq() : 0;
  ticket.source = MigrationSource::kGame;
  ticket.issuer_connected = true;
  ticket.load =
      CharacterLoad{.character = user.ReleaseCharacterData(),
                    .key_mapped = user.key_mapped(),
                    .account = user.account(),
                    .temporary_stats = user.TakeTemporaryStats(),
                    .summoned_familiar_id = user.carried_familiar_id()};
  user.set_state(user::UserState::kMigrated);
  sessions_by_character_.erase(user.character_id());
  if (!migrations_.Issue(ticket)) {
    util::LogError("[{}] No migration ticket left for character {}.", name(),
                   ticket.character_id);
    migrations_.Abandon(std::move(ticket));
    user.set_state(user::UserState::kDetached);
    user.socket().Close();
    return true;
  }
  sessions_.Move(user.account_id(), user.session(),
                 AccountLocation::kMigrating);
  if (world::party::PartyService* party =
          parties_.Find(static_cast<uint8_t>(channel->world_id()))) {
    party->OnUserMigrate(user.character_id(),
                         world::party::PartyMigration::kChannel);
  }
  user.socket().SendPacket(net::packets::client_socket::MigrateCommand(
      GetServerSettings().public_address, channel->port(),
      net::packets::client_socket::DestServerType::kGamePvE));
  util::LogInfo("[{}] Character {} goes back to channel {}.", name(),
                user.character_id(), channel->name());
  return true;
}

void CashShopServer::LeaveGame(user::User& user) {
  if (user.state() == user::UserState::kMigrated ||
      user.state() == user::UserState::kDetached) {
    return;
  }
  const CashShopSession* session = FindSession(user);
  world::party::PartyService* party = FindParty(user);
  world::guild::GuildService* guild =
      guilds_ == nullptr ? nullptr
                         : guilds_->Find(user.character_data().world_id());
  world::friends::FriendService* friends =
      friends_ == nullptr ? nullptr
                          : friends_->Find(user.character_data().world_id());
  // A second character must not read a trunk with this one's move still queued
  auto release = [&sessions = sessions_, account_id = user.account_id(),
                  session_id = user.session()] {
    sessions.Release(account_id, session_id);
  };
  if (user.dirty() && (session == nullptr || !session->move_in_flight)) {
    const uint64_t save_seq = user.mutable_character_data().TakeSaveSeq();
    user::SaveCharacter(
        database_,
        user::CharacterSnapshot{.character = user.ReleaseCharacterData(),
                                .key_mapped = user.key_mapped(),
                                .save_seq = save_seq},
        std::move(release));
  } else {
    user::AfterCharacterSaves(database_, user.character_id(),
                              std::move(release));
  }
  if (party != nullptr) {
    party->OnUserLeave(user.character_id());
  }
  if (guild != nullptr) {
    guild->OnUserLeave(user.character_id());
  }
  if (friends != nullptr) {
    friends->OnUserLeave(user.character_id());
  }
  if (chat_server_ != nullptr) {
    chat_server_->OnUserLeave(user.character_id(), user.session());
  }
  user.set_state(user::UserState::kDetached);
}

void CashShopServer::OnClose(net::ClientSocket& socket) {
  if (const std::shared_ptr<user::User> user = users_.Detach(socket)) {
    if (user->state() == user::UserState::kMigrated) {
      migrations_.OnIssuerClosed(user->character_id(), user->session());
    }
    CashShopSession* session = FindSession(*user);
    if (session != nullptr && session->request_pending) {
      session->closing = user;
      session->leave_requested = true;
    } else {
      LeaveGame(*user);
      sessions_by_character_.erase(user->character_id());
    }
  }
  util::LogInfo("[{}] {} disconnected.", tcp_server_.name(), socket.address());
}

void CashShopServer::FinishRequest(user::User& user, CashShopSession& session) {
  session.request_pending = false;
  session.move_in_flight = false;
  if (!session.leave_requested) {
    return;
  }
  session.leave_requested = false;
  if (session.closing != nullptr) {
    const std::shared_ptr<user::User> closing = std::move(session.closing);
    LeaveGame(*closing);
    sessions_by_character_.erase(closing->character_id());
    return;
  }
  if (!SendBack(user)) {
    user.socket().Close();
  }
}

void CashShopServer::QueryCash(user::User& user) {
  const uint32_t account_id = user.account_id();
  database_.Run(
      account_id, game_context_.get_executor(),
      [account_id](db::Connection& connection) {
        return db::ApplyCashCharges(connection, account_id,
                                    util::NowUnixMillis());
      },
      [this, weak = user.weak_from_this()](
          const db::Result<db::CashBalance>& result) {
        net::RunForClient(name(), weak, [&](user::User& user) {
          if (user.state() != user::UserState::kInCashShop) {
            return;
          }
          if (result) {
            user.mutable_account().set_cash_balance(*result);
          } else {
            util::LogError("[{}] Cash of account {}: {}", name(),
                           user.account_id(), result.error().message);
          }
          user.socket().SendPacket(
              cs::QueryCashResult(user.account().cash_balance()));
        });
      });
}

void CashShopServer::Buy(user::User& user, const cs::BuyRequest& request) {
  CashShopSession* session = FindSession(user);
  const auto refuse = [&user](const CashItemFailReason reason) {
    user.socket().SendPacket(
        cs::CashItemFailed(cs::CashItemResultType::kBuyFailed, reason));
  };
  if (session == nullptr || session->request_pending) {
    refuse(CashItemFailReason::kUnableToPurchase);
    return;
  }
  if (request.pay_type > std::numeric_limits<uint8_t>::max() ||
      !db::IsCashCurrency(static_cast<uint8_t>(request.pay_type))) {
    refuse(CashItemFailReason::kUnableToPurchase);
    return;
  }
  const auto currency = static_cast<db::CashCurrency>(request.pay_type);
  const int64_t now = util::NowUnixMillis();
  const game::cash_shop::Commodity* commodity =
      catalog_->Find(request.commodity_sn);
  const game::character::CharacterStat& stat =
      user.character_data().character_stat();
  const db::CashBalance balance = user.account().cash_balance();
  if (auto checked =
          game::cash_shop::CheckBuy({.commodity = commodity,
                                     .character_gender = stat.gender,
                                     .character_level = stat.level,
                                     .character_pop = stat.pop,
                                     .currency = currency,
                                     .balance = balance,
                                     .locker_size = session->locker.size(),
                                     .now = now});
      !checked) {
    refuse(checked.error());
    return;
  }
  if (item_sn_allocator_->available() < kSerialNumbersPerPurchase) {
    item_sn_allocator_->Prefetch();
    refuse(CashItemFailReason::kUnableToPurchase);
    return;
  }
  util::Rng rng(static_cast<uint64_t>(now) ^
                (uint64_t{user.character_id()} << 32U));
  auto item = game::item::CreateItem(
      game::item::ItemGrant{
          .item_id = commodity->item_id,
          .count = commodity->count,
          .source = game::item::ItemSource::kCashShop,
          .period_millis = int64_t{commodity->period} * kMillisPerDay,
          .variance = game::item::ItemVariance::kNone},
      now, rng);
  if (!item) {
    util::LogError("[{}] Commodity {} item {}: {}", name(), commodity->sn,
                   commodity->item_id,
                   game::item::ItemCreateErrorName(item.error()));
    refuse(CashItemFailReason::kUnableToPurchase);
    return;
  }
  const int64_t cash_item_sn = item_sn_allocator_->Take();
  const int64_t purchase_sn = item_sn_allocator_->Take();
  CashLockerItem bought = game::cash_shop::MakePurchasedItem(
      *commodity, std::move(*item), cash_item_sn, purchase_sn,
      user.account_id(), user.character_id());
  const uint8_t world_id = user.character_data().world_id();
  const std::optional<db::CashLockerRow> row = bought.ToRow(world_id);
  if (!row) {
    refuse(CashItemFailReason::kUnableToPurchase);
    return;
  }
  const db::CashPurchaseRow purchase{
      .purchase_sn = purchase_sn,
      .account_id = user.account_id(),
      .character_id = user.character_id(),
      .gift_to_account = 0,
      .commodity_sn = commodity->sn,
      .currency = currency,
      .price = commodity->price,
      .balance_before = db::BalanceOf(balance, currency),
      .created_at = now};
  session->request_pending = true;
  database_.Run(
      user.account_id(), game_context_.get_executor(),
      [purchase, locker_row = *row](db::Connection& connection) {
        return db::BuyCashItem(connection, purchase, locker_row,
                               game::cash_shop::kCashLockerSlotMax);
      },
      [this, weak = user.weak_from_this(), purchase,
       bought = std::move(bought)](
          const db::Result<db::BuyCashItemOutcome>& result) mutable {
        net::RunForClient(name(), weak, [&](user::User& user) {
          CashShopSession* session = FindSession(user);
          if (session == nullptr) {
            return;
          }
          const auto fail = [&user](const CashItemFailReason reason) {
            user.socket().SendPacket(
                cs::CashItemFailed(cs::CashItemResultType::kBuyFailed, reason));
          };
          if (!result) {
            util::LogError("[{}] Purchase {} of account {}: {}", name(),
                           purchase.purchase_sn, purchase.account_id,
                           result.error().message);
            fail(CashItemFailReason::kUnableToPurchase);
          } else {
            switch (*result) {
              case db::BuyCashItemOutcome::kCommitted:
              case db::BuyCashItemOutcome::kAlreadyCommitted: {
                db::CashBalance balance = user.account().cash_balance();
                db::BalanceOf(balance, purchase.currency) =
                    purchase.balance_before - purchase.price;
                user.mutable_account().set_cash_balance(balance);
                user.socket().SendPacket(cs::BuyDone(bought));
                user.socket().SendPacket(cs::QueryCashResult(balance));
                session->locker.push_back(std::move(bought));
                util::LogInfo(
                    "[{}] Character {} bought commodity {} for {} ({}).",
                    name(), user.character_id(), purchase.commodity_sn,
                    purchase.price, static_cast<int>(purchase.currency));
                break;
              }
              case db::BuyCashItemOutcome::kBalanceChanged:
                fail(CashItemFailReason::kItemChanged);
                if (user.state() == user::UserState::kInCashShop &&
                    !session->leave_requested) {
                  QueryCash(user);
                }
                break;
              case db::BuyCashItemOutcome::kLockerFull:
                fail(CashItemFailReason::kTooManyCashItems);
                break;
            }
          }
          FinishRequest(user, *session);
        });
      });
}

void CashShopServer::IncTrunkCount(user::User& user,
                                   const cs::IncTrunkCountRequest& request) {
  CashShopSession* session = FindSession(user);
  const auto refuse = [&user](const CashItemFailReason reason) {
    user.socket().SendPacket(cs::CashItemFailed(
        cs::CashItemResultType::kIncTrunkCountFailed, reason));
  };
  if (session == nullptr || session->request_pending ||
      request.pay_type > std::numeric_limits<uint8_t>::max() ||
      !db::IsCashCurrency(static_cast<uint8_t>(request.pay_type))) {
    refuse(CashItemFailReason::kUnableToPurchase);
    return;
  }
  const auto currency = static_cast<db::CashCurrency>(request.pay_type);
  const int64_t now = util::NowUnixMillis();
  int32_t price = game::constants::kTrunkSlotIncrementPrice;
  int32_t commodity_sn = 0;
  if (request.by_item) {
    const game::cash_shop::Commodity* commodity =
        catalog_->Find(request.commodity_sn);
    if (commodity == nullptr || !commodity->on_sale ||
        !commodity->InSellWindow(now) ||
        !game::item::IsTrunkCountIncItem(commodity->item_id) ||
        !commodity->Accepts(currency)) {
      refuse(CashItemFailReason::kNotOnSale);
      return;
    }
    price = commodity->price;
    commodity_sn = commodity->sn;
  }
  const uint16_t count_before = session->counts.trunk_slot_count;
  const int32_t count_after =
      count_before + game::constants::kTrunkSlotIncrement;
  if (std::cmp_greater(count_after, game::constants::kTrunkMaxSlotCount)) {
    refuse(CashItemFailReason::kUnableToPurchase);
    return;
  }
  const db::CashBalance balance = user.account().cash_balance();
  if (db::BalanceOf(balance, currency) < price) {
    refuse(CashItemFailReason::kNotEnoughCash);
    return;
  }
  if (item_sn_allocator_->available() == 0) {
    item_sn_allocator_->Prefetch();
    refuse(CashItemFailReason::kUnableToPurchase);
    return;
  }
  const db::CashPurchaseRow purchase{
      .purchase_sn = item_sn_allocator_->Take(),
      .account_id = user.account_id(),
      .character_id = user.character_id(),
      .gift_to_account = 0,
      .commodity_sn = commodity_sn,
      .currency = currency,
      .price = price,
      .balance_before = db::BalanceOf(balance, currency),
      .created_at = now};
  session->request_pending = true;
  database_.Run(
      user.account_id(), game_context_.get_executor(),
      [purchase, world_id = user.character_data().world_id(),
       before = static_cast<uint8_t>(count_before),
       after = static_cast<uint8_t>(count_after)](db::Connection& connection) {
        return db::IncTrunkCount(connection, purchase, world_id, before, after);
      },
      [this, weak = user.weak_from_this(), purchase,
       count_after](const db::Result<db::IncTrunkCountOutcome>& result) {
        net::RunForClient(name(), weak, [&](user::User& user) {
          CashShopSession* session = FindSession(user);
          if (session == nullptr) {
            return;
          }
          const bool committed =
              result &&
              (*result == db::IncTrunkCountOutcome::kCommitted ||
               *result == db::IncTrunkCountOutcome::kAlreadyCommitted);
          if (committed) {
            db::CashBalance balance = user.account().cash_balance();
            db::BalanceOf(balance, purchase.currency) =
                purchase.balance_before - purchase.price;
            user.mutable_account().set_cash_balance(balance);
            session->counts.trunk_slot_count =
                static_cast<uint16_t>(count_after);
            user.socket().SendPacket(
                cs::IncTrunkCountDone(session->counts.trunk_slot_count));
            user.socket().SendPacket(cs::QueryCashResult(balance));
            util::LogInfo("[{}] Character {} raised its trunk to {} slots.",
                          name(), user.character_id(), count_after);
          } else {
            if (!result) {
              util::LogError("[{}] Trunk purchase {} of account {}: {}", name(),
                             purchase.purchase_sn, purchase.account_id,
                             result.error().message);
            }
            user.socket().SendPacket(
                cs::CashItemFailed(cs::CashItemResultType::kIncTrunkCountFailed,
                                   CashItemFailReason::kUnableToPurchase));
          }
          FinishRequest(user, *session);
        });
      });
}

void CashShopServer::MoveLtoS(user::User& user,
                              const cs::MoveLtoSRequest& request) {
  CashShopSession* session = FindSession(user);
  const auto refuse = [&user](const CashItemFailReason reason) {
    user.socket().SendPacket(
        cs::CashItemFailed(cs::CashItemResultType::kMoveLtoSFailed, reason));
  };
  if (session == nullptr || session->request_pending) {
    refuse(CashItemFailReason::kCannotMove);
    return;
  }
  const auto found = std::ranges::find_if(
      session->locker, [&request](const CashLockerItem& item) {
        return item.cash_item_sn == request.cash_item_sn;
      });
  if (found == session->locker.end()) {
    refuse(CashItemFailReason::kItemChanged);
    return;
  }
  const game::inventory::InventoryType tab =
      TabOf(game::item::Base(found->item).item_id);
  if (!IsLockerTab(request.tab) || static_cast<uint8_t>(tab) != request.tab) {
    refuse(CashItemFailReason::kCannotMove);
    return;
  }
  if (!user.PlaceCashItem(tab, request.position, found->item)) {
    refuse(CashItemFailReason::kInventoryFull);
    return;
  }
  CashLockerItem moved = std::move(*found);
  session->locker.erase(found);
  session->request_pending = true;
  session->move_in_flight = true;
  const uint32_t account_id = user.account_id();
  const int64_t cash_item_sn = moved.cash_item_sn;
  const uint64_t edit_seq = user.edit_seq();
  user.set_in_flight_save_edit_seq(edit_seq);
  database_.Run(
      user.character_id(), game_context_.get_executor(),
      [account_id, cash_item_sn,
       snapshot = TakeSnapshot(user)](db::Connection& connection) {
        return db::MoveLockerToCharacter(connection, account_id, cash_item_sn,
                                         user::ToRows(snapshot));
      },
      [this, weak = user.weak_from_this(), tab, position = request.position,
       edit_seq, moved = std::move(moved)](
          const db::Result<db::CashMoveOutcome>& result) mutable {
        net::RunForClient(name(), weak, [&](user::User& user) {
          CashShopSession* session = FindSession(user);
          if (session == nullptr ||
              user.state() != user::UserState::kInCashShop) {
            return;
          }
          if (user.in_flight_save_edit_seq() == edit_seq) {
            user.set_in_flight_save_edit_seq(0);
          }
          const bool moved_ok =
              result && (*result == db::CashMoveOutcome::kMoved ||
                         *result == db::CashMoveOutcome::kAlreadyMoved);
          const game::inventory::InventoryItem* placed =
              user.character_data().inventory(tab).Find(position);
          if (moved_ok && placed != nullptr) {
            user.MarkSaved(edit_seq);
            user.socket().SendPacket(cs::MoveLtoSDone(position, placed->item));
          } else {
            if (!result) {
              util::LogError("[{}] Locker move {} of character {}: {}", name(),
                             moved.cash_item_sn, user.character_id(),
                             result.error().message);
            }
            static_cast<void>(user.TakeCashItem(tab, moved.cash_item_sn));
            session->locker.push_back(std::move(moved));
            user.socket().SendPacket(
                cs::CashItemFailed(cs::CashItemResultType::kMoveLtoSFailed,
                                   CashItemFailReason::kCannotMove));
          }
          FinishRequest(user, *session);
        });
      });
}

void CashShopServer::MoveStoL(user::User& user,
                              const cs::MoveStoLRequest& request) {
  CashShopSession* session = FindSession(user);
  const auto refuse = [&user](const CashItemFailReason reason) {
    user.socket().SendPacket(
        cs::CashItemFailed(cs::CashItemResultType::kMoveStoLFailed, reason));
  };
  if (session == nullptr || session->request_pending ||
      !IsLockerTab(request.tab) || request.cash_item_sn == 0) {
    refuse(CashItemFailReason::kCannotMove);
    return;
  }
  if (session->locker.size() >= game::cash_shop::kCashLockerSlotMax) {
    refuse(CashItemFailReason::kTooManyCashItems);
    return;
  }
  const auto tab = static_cast<game::inventory::InventoryType>(request.tab);
  std::optional<game::inventory::InventoryItem> taken =
      user.TakeCashItem(tab, request.cash_item_sn);
  if (!taken) {
    refuse(CashItemFailReason::kItemChanged);
    return;
  }
  const int64_t now = util::NowUnixMillis();
  CashLockerItem stored{.cash_item_sn = request.cash_item_sn,
                        .account_id = user.account_id(),
                        .character_id = user.character_id(),
                        .commodity_sn = 0,
                        .buy_character_name = {},
                        .payback_rate = 0,
                        .discount_rate = 0,
                        .order_no = 0,
                        .product_no = 0,
                        .refundable = 0,
                        .source_flag = 0,
                        .purchase_sn = 0,
                        .item = taken->item};
  const std::optional<db::CashLockerRow> row =
      stored.ToRow(user.character_data().world_id());
  if (!game::cash_shop::IsMovableToLocker(taken->item, now) ||
      TabOf(game::item::Base(taken->item).item_id) != tab || !row) {
    user.RestoreCashItem(tab, std::move(*taken));
    refuse(CashItemFailReason::kCannotMove);
    return;
  }
  session->request_pending = true;
  session->move_in_flight = true;
  const uint64_t edit_seq = user.edit_seq();
  user.set_in_flight_save_edit_seq(edit_seq);
  database_.Run(
      user.character_id(), game_context_.get_executor(),
      [locker_row = *row,
       snapshot = TakeSnapshot(user)](db::Connection& connection) {
        return db::MoveCharacterToLocker(connection, locker_row,
                                         user::ToRows(snapshot));
      },
      [this, weak = user.weak_from_this(), tab, edit_seq,
       taken = std::move(*taken), stored = std::move(stored)](
          const db::Result<db::CashMoveOutcome>& result) mutable {
        net::RunForClient(name(), weak, [&](user::User& user) {
          CashShopSession* session = FindSession(user);
          if (session == nullptr ||
              user.state() != user::UserState::kInCashShop) {
            return;
          }
          if (user.in_flight_save_edit_seq() == edit_seq) {
            user.set_in_flight_save_edit_seq(0);
          }
          if (result && (*result == db::CashMoveOutcome::kMoved ||
                         *result == db::CashMoveOutcome::kAlreadyMoved)) {
            user.MarkSaved(edit_seq);
            user.socket().SendPacket(cs::MoveStoLDone(stored));
            session->locker.push_back(std::move(stored));
          } else {
            if (!result) {
              util::LogError("[{}] Locker move {} of character {}: {}", name(),
                             stored.cash_item_sn, user.character_id(),
                             result.error().message);
            }
            user.RestoreCashItem(tab, std::move(taken));
            user.socket().SendPacket(
                cs::CashItemFailed(cs::CashItemResultType::kMoveStoLFailed,
                                   CashItemFailReason::kCannotMove));
          }
          FinishRequest(user, *session);
        });
      });
}

void CashShopServer::SetWish(user::User& user, const cs::WishList& wishes) {
  const bool valid = std::ranges::all_of(wishes, [this](const int32_t sn) {
    const game::cash_shop::Commodity* commodity = catalog_->Find(sn);
    return sn == 0 || (commodity != nullptr && commodity->on_sale);
  });
  if (!valid) {
    user.socket().SendPacket(
        cs::CashItemFailed(cs::CashItemResultType::kSetWishFailed,
                           CashItemFailReason::kNotOnSale));
    return;
  }
  std::vector<game::character::WishItem>& records =
      user.mutable_character_data().mutable_records().wish_items;
  records.clear();
  for (size_t slot = 0; slot < wishes.size(); ++slot) {
    if (wishes.at(slot) != 0) {
      records.push_back({.slot = static_cast<uint8_t>(slot),
                         .commodity_sn = wishes.at(slot)});
    }
  }
  user.MarkDirty();
  user.socket().SendPacket(cs::SetWishDone(wishes));
}

}  // namespace lonems::server
