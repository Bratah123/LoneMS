#include "server/channel/mini_room/shop/entrusted_shop.h"

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include "db/connection.h"
#include "db/database.h"
#include "db/entrusted_shop_repository.h"
#include "game/constants/social/mini_room_constants.h"
#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "game/field/pool/mini_room_pool.h"
#include "game/field/pool/npc_pool.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/mini_room/mini_room.h"
#include "game/npc/npc.h"
#include "net/packet_handler.h"
#include "net/packets/mini_room/mini_room_packet.h"
#include "net/packets/store_bank_dlg/store_bank_packet.h"
#include "net/packets/wvs_context/entrusted_shop_packet.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/character_save.h"
#include "user/inventory/user_inventory.h"
#include "user/migration/user_save.h"
#include "user/script/user_conversation.h"
#include "user/social/user_mini_room.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "world/channel.h"

namespace lonems::server {

namespace {

namespace bank_packets = net::packets::store_bank_dlg;
using game::constants::EntrustedShopCheckResult;
using game::constants::StoreBankGetAllResult;
using game::mini_room::EntrustedShop;
using game::mini_room::EntrustedShopState;
using game::mini_room::RemoteShopControl;

// CStoreBankDlg::OnPacket 0xD3D220 type 43 channel. No-shop field shows 4235
constexpr uint8_t kNoShopChannel = 0;

constexpr user::UserActivities kEntrustedShopCheckBlockers{
    user::UserActivity::kMiniRoom, user::UserActivity::kMiniRoomSave};
constexpr user::UserActivities kStoreBankBlockers{
    user::UserActivity::kStoreBank, user::UserActivity::kMiniRoom};

bool CanOpenStoreBank(const user::User& user) {
  return !user.Busy(kStoreBankBlockers) &&
         std::holds_alternative<std::monostate>(
             user.conversation().npc_dialog());
}

[[nodiscard]] int64_t EntrustedShopDurationMillis() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             game::constants::kEntrustedShopDuration)
      .count();
}

// The row says open and its time has not run out. Expiry writes no row
[[nodiscard]] bool IsShopOpen(const db::EntrustedShopRow& row,
                              const int64_t now) {
  return row.state == std::to_underlying(EntrustedShopState::kOpen) &&
         row.opened_at + EntrustedShopDurationMillis() > now;
}

// The client echoed the LP 71 case 17 it got, and still holds the controller
[[nodiscard]] bool MatchesRemoteShopPermit(
    const user::User& user, const game::mini_room::RemoteShopPermit& permit,
    const uint32_t sn, const RemoteShopControl& control) {
  return permit.sn == sn && permit.control == control &&
         game::mini_room::HoldsRemoteShopControl(user.character_data(), control,
                                                 util::NowUnixMillis());
}

}  // namespace

db::Status WriteShop(db::Connection& connection,
                     const game::mini_room::EntrustedShopSnapshot& shop) {
  if (shop.remove) {
    return db::DeleteEntrustedShop(connection, shop.rows.account_id,
                                   shop.rows.world_id);
  }
  if (shop.create) {
    const db::Result<bool> inserted =
        db::InsertEntrustedShop(connection, shop.rows);
    if (!inserted) {
      return std::unexpected(inserted.error());
    }
    if (!*inserted) {
      return std::unexpected(db::DbError{.code = db::kErrorException,
                                         .message = "the store exists"});
    }
    return {};
  }
  const db::Result<bool> saved = db::SaveEntrustedShop(connection, shop.rows);
  if (!saved) {
    return std::unexpected(saved.error());
  }
  return {};
}

// The store alone, after its joint save failed and the sockets closed
void RetryStoreWrite(
    ChannelServer& server, const uint64_t shard_key,
    std::shared_ptr<const game::mini_room::EntrustedShopSnapshot> shop) {
  server.database().Run(
      shard_key, server.game_context().get_executor(),
      [shop](db::Connection& connection) {
        return connection.Transaction(
            [&] { return WriteShop(connection, *shop); });
      },
      [account_id = shop->rows.account_id](const db::Status& status) {
        if (!status) {
          util::LogError("[MiniRoom] Store of account {} not written: {}",
                         account_id, status.error().message);
        }
      });
}

void CheckEntrustedShop(ChannelServer& server, user::User& user,
                        const int16_t position) {
  const auto refuse = [&user](const EntrustedShopCheckResult result) {
    user.socket().SendPacket(
        net::packets::wvs_context::EntrustedShopCheckResult(result));
  };
  const game::inventory::InventoryItem* permit =
      user.character_data()
          .inventory(game::inventory::InventoryType::kCash)
          .Find(position);
  const int32_t item_id =
      permit != nullptr ? game::item::Base(permit->item).item_id : 0;
  if (permit == nullptr ||
      game::item::ItemSubType(item_id) !=
          game::constants::kEntrustedShopPermitType ||
      user.character_data().character_stat().level <
          game::constants::kEntrustedShopMinLevel ||
      user.Busy(kEntrustedShopCheckBlockers)) {
    refuse(EntrustedShopCheckResult::kUnavailable);
    return;
  }
  const uint32_t account_id = user.account_id();
  const uint8_t world_id = user.character_data().world_id();
  server.database().Run(
      account_id, server.game_context().get_executor(),
      [account_id, world_id](db::Connection& connection) {
        return db::LoadEntrustedShop(connection, account_id, world_id);
      },
      [&server, weak = user.weak_from_this(), position,
       item_id](db::Result<std::optional<db::EntrustedShopRows>> rows) {
        net::RunForClient(server.name(), weak, [&](user::User& loaded) {
          if (!rows) {
            util::LogError("[MiniRoom] Store check of account {} failed: {}",
                           loaded.account_id(), rows.error().message);
            loaded.socket().SendPacket(
                net::packets::wvs_context::EntrustedShopCheckResult(
                    EntrustedShopCheckResult::kUnavailable));
            return;
          }
          if (!*rows) {
            loaded.mini_room().set_entrusted_shop_permit(position, item_id);
            loaded.socket().SendPacket(
                net::packets::wvs_context::EntrustedShopCheckResult(
                    EntrustedShopCheckResult::kAvailable));
            return;
          }
          const db::EntrustedShopRows& found = **rows;
          const db::EntrustedShopRow& row = found.shop;
          if (IsShopOpen(row, util::NowUnixMillis())) {
            loaded.socket().SendPacket(
                net::packets::wvs_context::EntrustedShopAlreadyOpen(
                    row.field_id, row.channel));
            return;
          }
          loaded.socket().SendPacket(
              net::packets::wvs_context::EntrustedShopCheckResult(
                  EntrustedShopCheckResult::kRetrieveFromStoreBank));
        });
      });
}

void OpenRemoteShop(ChannelServer& server, user::User& user,
                    const int16_t position) {
  const game::inventory::InventoryItem* controller =
      user.character_data()
          .inventory(game::inventory::InventoryType::kCash)
          .Find(position);
  const RemoteShopControl control{
      .position = position,
      .cash_item_sn = controller != nullptr
                          ? game::item::Base(controller->item).cash_item_sn
                          : 0};
  if (controller == nullptr ||
      !game::mini_room::HoldsRemoteShopControl(user.character_data(), control,
                                               util::NowUnixMillis()) ||
      user.field() == nullptr || user.mini_room().mini_room_sn() != 0 ||
      user.Busy(kEntrustedShopCheckBlockers)) {
    util::LogDebug("[MiniRoom] {} cannot use a Store Remote Controller at {}",
                   user.character_id(), position);
    return;
  }
  const uint32_t account_id = user.account_id();
  const uint8_t world_id = user.character_data().world_id();
  server.database().Run(
      account_id, server.game_context().get_executor(),
      [account_id, world_id](db::Connection& connection) {
        return db::LoadEntrustedShop(connection, account_id, world_id);
      },
      [&server, weak = user.weak_from_this(),
       control](db::Result<std::optional<db::EntrustedShopRows>> rows) {
        net::RunForClient(server.name(), weak, [&](user::User& loaded) {
          const auto no_shop = [&loaded] {
            loaded.socket().SendPacket(
                net::packets::wvs_context::EntrustedShopGetPosResult(
                    game::constants::kStoreBankNoShopField,
                    game::constants::kNoRemoteShopChannel));
          };
          const int64_t now = util::NowUnixMillis();
          if (!rows) {
            util::LogError("[MiniRoom] Remote store of account {} failed: {}",
                           loaded.account_id(), rows.error().message);
            no_shop();
            return;
          }
          if (!*rows || !IsShopOpen((*rows)->shop, now)) {
            no_shop();
            return;
          }
          const db::EntrustedShopRow& row = (*rows)->shop;
          if (row.channel != server.channel().channel_id()) {
            loaded.socket().SendPacket(
                net::packets::wvs_context::EntrustedShopGetPosResult(
                    row.field_id, row.channel));
            return;
          }
          if (loaded.field() == nullptr ||
              loaded.mini_room().mini_room_sn() != 0 ||
              !game::mini_room::HoldsRemoteShopControl(loaded.character_data(),
                                                       control, now)) {
            return;
          }
          const game::field::FieldKey key{.field_id = row.field_id};
          const game::field::Field* shop_field =
              server.field_manager().Find(key);
          const game::mini_room::MiniRoom* room =
              shop_field != nullptr
                  ? shop_field->mini_room_pool().FindEntrustedOfAccount(
                        loaded.account_id())
                  : nullptr;
          if (room == nullptr ||
              room->entrusted_shop()->state != EntrustedShopState::kOpen) {
            no_shop();
            return;
          }
          loaded.mini_room().set_remote_shop_permit(
              game::mini_room::RemoteShopPermit{
                  .field = key, .sn = room->sn(), .control = control});
          loaded.socket().SendPacket(
              net::packets::wvs_context::EntrustedShopEnter(room->sn(),
                                                            control));
        });
      });
}

void CheckRemoteShopSsn2(user::User& user, const uint32_t sn,
                         const RemoteShopControl& control) {
  const std::optional<game::mini_room::RemoteShopPermit>& permit =
      user.mini_room().remote_shop_permit();
  if (!permit || !MatchesRemoteShopPermit(user, *permit, sn, control)) {
    user.socket().SendPacket(net::packets::mini_room::EnterResultRefused(
        game::constants::MiniRoomEnterResult::kNoRoom));
    return;
  }
  user.socket().SendPacket(
      net::packets::mini_room::CheckSsn2RemoteEnter(sn, control));
}

void EnterRemoteShop(user::User& user, const uint32_t sn,
                     const RemoteShopControl& control,
                     const std::chrono::steady_clock::time_point now) {
  const std::optional<game::mini_room::RemoteShopPermit> permit =
      user.mini_room().remote_shop_permit();
  user.mini_room().set_remote_shop_permit(std::nullopt);
  game::field::Field* field = user.field();
  game::field::Field* shop_field =
      field != nullptr && permit &&
              MatchesRemoteShopPermit(user, *permit, sn, control)
          ? field->manager().Find(permit->field)
          : nullptr;
  if (shop_field == nullptr) {
    user.socket().SendPacket(net::packets::mini_room::EnterResultRefused(
        game::constants::MiniRoomEnterResult::kNoRoom));
    return;
  }
  if (shop_field == field) {
    shop_field->mini_room_pool().OnEnter(user, sn, {}, now);
    return;
  }
  shop_field->mini_room_pool().OnRemoteEnter(user, sn, now);
}

void OpenStoreBank(ChannelServer& server, user::User& user,
                   const int32_t npc_template_id) {
  const game::field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t selected_npc = user.conversation().selected_npc_object_id();
  const game::npc::Npc* npc =
      selected_npc == 0 ? field->npc_pool().FindByTemplate(npc_template_id)
                        : field->npc_pool().Find(selected_npc);
  if (npc == nullptr || npc->template_id() != npc_template_id ||
      !CanOpenStoreBank(user)) {
    util::LogDebug("[MiniRoom] {} cannot open Fredrick {}", user.character_id(),
                   npc_template_id);
    return;
  }
  const uint32_t account_id = user.account_id();
  const uint8_t world_id = user.character_data().world_id();
  const uint8_t field_key = user.field_key();
  const uint32_t npc_object_id = npc->object_id();
  server.database().Run(
      account_id, server.game_context().get_executor(),
      [account_id, world_id](db::Connection& connection) {
        return db::LoadEntrustedShop(connection, account_id, world_id);
      },
      [&server, weak = user.weak_from_this(), npc_template_id, field_key,
       npc_object_id](db::Result<std::optional<db::EntrustedShopRows>> rows) {
        net::RunForClient(server.name(), weak, [&](user::User& loaded) {
          if (loaded.field() == nullptr || loaded.field_key() != field_key ||
              loaded.field()->npc_pool().Find(npc_object_id) == nullptr ||
              HasOpenConversation(server, loaded) ||
              !CanOpenStoreBank(loaded)) {
            return;
          }
          if (!rows) {
            util::LogError("[MiniRoom] Fredrick load of account {} failed: {}",
                           loaded.account_id(), rows.error().message);
            loaded.socket().SendPacket(bank_packets::StoreBankUnavailable());
            return;
          }
          if (!*rows) {
            loaded.socket().SendPacket(bank_packets::StoreBankShopOpen(
                npc_template_id, game::constants::kStoreBankNoShopField,
                kNoShopChannel));
            return;
          }
          const db::EntrustedShopRows& found = **rows;
          if (IsShopOpen(found.shop, util::NowUnixMillis())) {
            loaded.socket().SendPacket(bank_packets::StoreBankShopOpen(
                npc_template_id, found.shop.field_id, found.shop.channel));
            return;
          }
          game::mini_room::StoreBankSession session{
              .npc_template_id = npc_template_id,
              .shop = game::mini_room::EntrustedShopFromRows(found),
              .get_all_in_flight = false};
          if (session.shop.closed_at == 0) {
            session.shop.closed_at =
                session.shop.opened_at + EntrustedShopDurationMillis();
          }
          loaded.socket().SendPacket(
              bank_packets::OpenStoreBankDlg(npc_template_id, session.shop));
          loaded.mini_room().set_store_bank(std::move(session));
        });
      });
}

namespace {

void GetAllFromStoreBank(ChannelServer& server, user::User& user) {
  game::mini_room::StoreBankSession* bank = user.mini_room().store_bank();
  const auto answer = [&user](const StoreBankGetAllResult result) {
    user.socket().SendPacket(bank_packets::StoreBankGetAllResult(result));
  };
  if (bank == nullptr || bank->get_all_in_flight) {
    answer(StoreBankGetAllResult::kRefresh);
    return;
  }
  EntrustedShop& shop = bank->shop;
  const int64_t fee = game::mini_room::GetStoreBankFee(
      shop.money, shop.closed_at, util::NowUnixMillis());
  const int64_t money = shop.money - fee;
  if (money != 0 && !user.inventory().CanIncMoney(money)) {
    answer(StoreBankGetAllResult::kOverMoney);
    return;
  }
  std::vector<game::inventory::InventoryItem> items;
  std::vector<game::item::ItemSlot> slots;
  for (const game::mini_room::EntrustedShopItem& item : shop.items) {
    if (item.bundles != 0) {
      items.push_back(item.item);
      slots.push_back(item.item.item);
    }
  }
  if (!slots.empty()) {
    const auto plan =
        game::inventory::PlanPlaceMany(user.character_data(), slots);
    if (!plan) {
      answer(plan.error() == game::inventory::InventoryError::kOnlyItem
                 ? StoreBankGetAllResult::kOnlyItem
                 : StoreBankGetAllResult::kNoSlot);
      return;
    }
    if (!user.mini_room().PlaceItems(items, false)) {
      answer(StoreBankGetAllResult::kNoSlot);
      return;
    }
  }
  if (money != 0) {
    std::ignore = user.inventory().IncMoney(money, false);
  }
  bank->get_all_in_flight = true;
  util::LogInfo("[MiniRoom] {} took {} items and {} mesos from Fredrick ({})",
                user.character_id(), items.size(), money, fee);
  const uint64_t edit_seq = user.mini_room().BeginMiniRoomSave();
  std::vector<user::CharacterSnapshot> snapshots;
  snapshots.push_back(
      user.save().SnapshotCharacterData(std::chrono::steady_clock::now()));
  const uint32_t account_id = shop.account_id;
  const uint8_t world_id = shop.world_id;
  user::SaveCharacters(
      server.database(), account_id, server.game_context().get_executor(),
      std::move(snapshots),
      [account_id, world_id](db::Connection& connection) {
        return db::DeleteEntrustedShop(connection, account_id, world_id);
      },
      [&server, weak = user.weak_from_this(), edit_seq, account_id,
       world_id](const bool committed) {
        if (!committed) {
          auto removed =
              std::make_shared<game::mini_room::EntrustedShopSnapshot>();
          removed->rows.account_id = account_id;
          removed->rows.world_id = world_id;
          removed->remove = true;
          RetryStoreWrite(server, account_id, std::move(removed));
        }
        net::RunForClient(server.name(), weak, [&](user::User& saved) {
          saved.mini_room().FinishMiniRoomSave(edit_seq, committed);
          if (!committed) {
            return;
          }
          saved.mini_room().set_store_bank(std::nullopt);
          saved.socket().SendPacket(bank_packets::StoreBankGetAllResult(
              StoreBankGetAllResult::kSuccess));
        });
      });
}

}  // namespace

void OnStoreBankRequest(ChannelServer& server, user::User& user,
                        const game::constants::StoreBankRequest request) {
  switch (request) {
    case game::constants::StoreBankRequest::kCalculateFee: {
      const game::mini_room::StoreBankSession* bank =
          user.mini_room().store_bank();
      if (bank == nullptr) {
        user.socket().SendPacket(bank_packets::StoreBankUnavailable());
        return;
      }
      const int64_t now = util::NowUnixMillis();
      user.socket().SendPacket(bank_packets::StoreBankFee(
          game::mini_room::GetStoreBankDays(bank->shop.closed_at, now),
          game::mini_room::GetStoreBankFee(bank->shop.money,
                                           bank->shop.closed_at, now)));
      return;
    }
    case game::constants::StoreBankRequest::kGetAll:
      GetAllFromStoreBank(server, user);
      return;
    case game::constants::StoreBankRequest::kClose:
      if (user.mini_room().store_bank() != nullptr &&
          !user.mini_room().store_bank()->get_all_in_flight) {
        user.mini_room().set_store_bank(std::nullopt);
      }
      return;
  }
}

void CloseEntrustedShopsAtStart(ChannelServer& server) {
  const uint8_t world_id = std::to_underlying(server.channel().world_id());
  const uint8_t channel = server.channel().channel_id();
  const int64_t now = util::NowUnixMillis();
  server.database().Run(
      world_id, [world_id, channel, now](db::Connection& connection) {
        return db::CloseOpenEntrustedShops(connection, world_id, channel, now);
      });
}

}  // namespace lonems::server
