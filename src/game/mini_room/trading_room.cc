#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/constants/character/level_constants.h"
#include "game/constants/social/mini_room_constants.h"
#include "game/field/field.h"
#include "game/field/pool/mini_room_pool.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/mini_room/mini_room.h"
#include "net/packets/mini_room/mini_room_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/social/user_mini_room.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"

namespace lonems::game::mini_room {

namespace {

namespace packets = net::packets::mini_room;
using constants::MiniRoomEnterResult;
using constants::MiniRoomInviteResult;
using constants::MiniRoomLeaveReason;

[[nodiscard]] int32_t DayNumber(const int64_t now) {
  return static_cast<int32_t>(now / constants::kMillisPerDay);
}

// What a low level character may still trade today, or nullopt for no limit
[[nodiscard]] std::optional<int64_t> TradeMoneyLeft(
    const character::CharacterData& character, const int64_t now) {
  if (character.character_stat().level > constants::kTradeMoneyLimitLevel) {
    return std::nullopt;
  }
  const int64_t used = character.trade_money_day() == DayNumber(now)
                           ? character.trade_money_today()
                           : 0;
  return std::max<int64_t>(0, constants::kTradeMoneyDailyLimit - used);
}

}  // namespace

void MiniRoomPool::OnCreateTrade(user::User& user) {
  if (user.mini_room().mini_room_sn() != 0) {
    util::LogDebug("[MiniRoom] {} created a trade while in a room",
                   user.character_id());
    return;
  }
  if (!CanUseRoom(user)) {
    RefuseEnter(user, MiniRoomEnterResult::kBusy, "not free to trade");
    return;
  }
  MiniRoom room(MiniRoomType::kTradingRoom, constants::kTradingRoomMaxUsers,
                TradingRoom{});
  const field::ObjectId sn = rooms_.Insert(std::move(room));
  MiniRoom* created = rooms_.Find(sn);
  created->set_sn(sn);
  created->set_position(user.position().x, user.position().y);
  Join(*created, user, kOwnerSlot, MiniRoomClock::now());
  util::LogDebug("[MiniRoom] {} opened trade {}", user.character_id(), sn);
}

void MiniRoomPool::OnInvite(user::User& user, const uint32_t target_id,
                            const MiniRoomClock::time_point now) {
  MiniRoom* room = RoomOf(user);
  TradingRoom* trade = room != nullptr ? room->trading_room() : nullptr;
  if (trade == nullptr || room->user(kOwnerSlot) != user.character_id() ||
      room->user_count() != 1) {
    util::LogDebug("[MiniRoom] {} invited with no trade of its own",
                   user.character_id());
    return;
  }
  user::User* target = field_.user_pool().Find(target_id);
  if (target == nullptr || target == &user) {
    user.socket().SendPacket(
        packets::InviteResult(MiniRoomInviteResult::kNoCharacter, {}));
    return;
  }
  if (!user.mini_room().TryMiniRoomInvite(now) || !CanUseRoom(*target)) {
    user.socket().SendPacket(packets::InviteResult(
        MiniRoomInviteResult::kCannotInvite, NameOf(*target)));
    return;
  }
  trade->invited = target_id;
  target->socket().SendPacket(
      packets::Invite(room->type(), NameOf(user), room->sn()));
}

void MiniRoomPool::OnInviteResult(user::User& user, const field::ObjectId sn,
                                  const uint8_t code) {
  MiniRoom* room = rooms_.Find(sn);
  TradingRoom* trade = room != nullptr ? room->trading_room() : nullptr;
  if (trade == nullptr || trade->invited != user.character_id()) {
    return;
  }
  trade->invited = 0;
  user::User* inviter = UserAt(*room, kOwnerSlot);
  if (inviter == nullptr) {
    return;
  }
  const auto result = code == std::to_underlying(MiniRoomInviteResult::kBlocked)
                          ? MiniRoomInviteResult::kBlocked
                          : MiniRoomInviteResult::kRejected;
  inviter->socket().SendPacket(packets::InviteResult(result, NameOf(user)));
}

void MiniRoomPool::CancelTrade(MiniRoom& room, const MiniRoomLeaveReason reason,
                               const user::User* leaver) {
  const field::ObjectId sn = room.sn();
  const std::array<user::User*, constants::kTradingRoomMaxUsers> users{
      UserAt(room, 0), UserAt(room, 1)};
  for (uint8_t slot = 0; slot < constants::kTradingRoomMaxUsers; ++slot) {
    if (users[slot] == nullptr) {
      continue;
    }
    ReleaseHolds(room, slot);
    users[slot]->mini_room().set_mini_room_sn(0);
    const auto other = static_cast<uint8_t>(1 - slot);
    if (users[slot] != leaver && users[other] != nullptr) {
      users[slot]->socket().SendPacket(packets::Leave(other, reason));
    }
  }
  rooms_.Erase(sn);
}

void MiniRoomPool::OnTradePutItem(user::User& user,
                                  const TradePutItemRequest& request,
                                  const MiniRoomClock::time_point now) {
  uint8_t slot = 0;
  MiniRoom* room = RoomOf(user, &slot);
  TradingRoom* trade = room != nullptr ? room->trading_room() : nullptr;
  const auto refuse = [&](const std::string_view reason) {
    util::LogDebug("[MiniRoom] {} trade put refused: {}", user.character_id(),
                   reason);
    user.inventory().ApplyInventoryChange({}, true);
  };
  if (trade == nullptr || room->user_count() != room->max_users()) {
    refuse("no partner");
    return;
  }
  TradeSide& side = trade->sides[slot];
  if (trade->locked()) {
    refuse("already confirmed");
    return;
  }
  if (request.slot < 1 || request.slot > constants::kTradingRoomSlotCount ||
      side.items[request.slot - 1U]) {
    refuse("bad trade slot");
    return;
  }
  if (request.tab < inventory::InventoryType::kEquip ||
      request.tab > inventory::InventoryType::kEtc) {
    refuse("bad tab");
    return;
  }
  const character::CharacterData& character = user.character_data();
  const inventory::Inventory& inventory = character.inventory(request.tab);
  const inventory::InventoryItem* slot_item = inventory.Find(request.position);
  if (request.position < 1 ||
      std::cmp_greater(request.position, inventory.slot_count()) ||
      slot_item == nullptr || inventory.held(request.position) != 0) {
    refuse("no free item there");
    return;
  }
  const item::ItemSlotBase& base = item::Base(slot_item->item);
  const auto* bundle = std::get_if<item::ItemSlotBundle>(&slot_item->item);
  const int32_t number = bundle != nullptr ? bundle->number : 1;
  const int64_t unix_now = util::NowUnixMillis();
  if (!item::CanTrade(slot_item->item, character) || base.IsExpired(unix_now)) {
    user.socket().SendPacket(packets::TradeRestraintItem());
    refuse("not tradable");
    return;
  }
  if (request.count <= 0 || request.count > number ||
      (item::IsRechargeableItem(base.item_id) && request.count != number)) {
    refuse("bad count");
    return;
  }
  (void)now;
  const HeldOffer offer{.tab = request.tab,
                        .position = request.position,
                        .sn = slot_item->sn,
                        .item_id = base.item_id,
                        .count = request.count};
  user.mini_room().HoldItem(request.tab, request.position, request.count);
  side.items[request.slot - 1U] = offer;
  const std::optional<item::ItemSlot> shown =
      OfferedItem(user.character_data(), offer, offer.count);
  if (!shown) {
    return;
  }
  for (uint8_t viewer = 0; viewer < room->max_users(); ++viewer) {
    if (user::User* member = UserAt(*room, viewer)) {
      member->socket().SendPacket(
          packets::TradePutItem(viewer == slot ? 0 : 1, request.slot, *shown));
    }
  }
}

void MiniRoomPool::OnTradePutMoney(user::User& user, const int64_t money,
                                   const MiniRoomClock::time_point now) {
  uint8_t slot = 0;
  MiniRoom* room = RoomOf(user, &slot);
  TradingRoom* trade = room != nullptr ? room->trading_room() : nullptr;
  const auto unlock = [&] {
    user.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
  };
  if (trade == nullptr || room->user_count() != room->max_users() ||
      !user.mini_room().TryMiniRoomRequest(now)) {
    unlock();
    return;
  }
  TradeSide& side = trade->sides[slot];
  const character::CharacterData& character = user.character_data();
  if (trade->locked() || money < 0 || money > constants::kMaxMoney ||
      money > character.character_stat().money) {
    unlock();
    return;
  }
  if (const auto left = TradeMoneyLeft(character, util::NowUnixMillis());
      left && money > *left) {
    user.socket().SendPacket(packets::TradeMoneyLimit());
    unlock();
    return;
  }
  side.money = money;
  unlock();
  for (uint8_t viewer = 0; viewer < room->max_users(); ++viewer) {
    if (user::User* member = UserAt(*room, viewer)) {
      member->socket().SendPacket(
          packets::TradePutMoney(viewer == slot ? 0 : 1, money));
    }
  }
}

std::optional<MiniRoomSave> MiniRoomPool::OnTrade(
    user::User& user, const std::span<const TradeItemCheck> items,
    const MiniRoomClock::time_point now) {
  (void)items;
  uint8_t slot = 0;
  MiniRoom* room = RoomOf(user, &slot);
  TradingRoom* trade = room != nullptr ? room->trading_room() : nullptr;
  if (trade == nullptr || room->user_count() != room->max_users()) {
    return std::nullopt;
  }
  if (trade->sides[slot].confirmed) {
    return std::nullopt;
  }
  trade->sides[slot].confirmed = true;
  if (!trade->sides[1 - slot].confirmed) {
    if (user::User* partner = UserAt(*room, static_cast<uint8_t>(1 - slot))) {
      partner->socket().SendPacket(packets::Trade());
    }
    return std::nullopt;
  }
  return CommitTrade(*room, now);
}

std::optional<MiniRoomSave> MiniRoomPool::OnItemCrc(
    user::User& user, const std::span<const TradeItemCheck> items,
    const MiniRoomClock::time_point now) {
  (void)now;
  uint8_t slot = 0;
  MiniRoom* room = RoomOf(user, &slot);
  TradingRoom* trade = room != nullptr ? room->trading_room() : nullptr;
  if (trade == nullptr) {
    return std::nullopt;
  }
  const TradeSide& partner = trade->sides[1 - slot];
  size_t offered = 0;
  for (const auto& offer : partner.items) {
    offered += offer ? 1 : 0;
  }
  const bool matches =
      items.size() == offered &&
      std::ranges::all_of(items, [&](const TradeItemCheck& check) {
        return std::ranges::any_of(partner.items, [&](const auto& offer) {
          return offer && offer->item_id == check.item_id;
        });
      });
  if (!matches) {
    util::LogDebug("[MiniRoom] {} trade item check failed",
                   user.character_id());
    CancelTrade(*room, MiniRoomLeaveReason::kItemCrcFailed, nullptr);
  }
  return std::nullopt;
}

std::optional<MiniRoomSave> MiniRoomPool::CommitTrade(
    MiniRoom& room, const MiniRoomClock::time_point now) {
  (void)now;
  TradingRoom& trade = *room.trading_room();
  std::array<user::User*, constants::kTradingRoomMaxUsers> users{
      UserAt(room, 0), UserAt(room, 1)};
  if (users[0] == nullptr || users[1] == nullptr) {
    CancelTrade(room, MiniRoomLeaveReason::kClosed, nullptr);
    return std::nullopt;
  }
  const int64_t unix_now = util::NowUnixMillis();
  const auto fail = [&](const MiniRoomLeaveReason reason,
                        const std::string_view why) {
    util::LogDebug("[MiniRoom] trade {} failed: {}", room.sn(), why);
    CancelTrade(room, reason, nullptr);
    return std::nullopt;
  };
  std::array<std::vector<item::ItemSlot>, 2> incoming;
  for (size_t side = 0; side < 2; ++side) {
    const character::CharacterData& giver = users[side]->character_data();
    for (const auto& offer : trade.sides[side].items) {
      if (!offer) {
        continue;
      }
      if (!IsOfferIntact(giver, *offer, unix_now)) {
        return fail(MiniRoomLeaveReason::kTradeFail, "an offer changed");
      }
      std::optional<item::ItemSlot> item =
          OfferedItem(giver, *offer, offer->count);
      if (!item) {
        return fail(MiniRoomLeaveReason::kTradeFail, "an offer is gone");
      }
      incoming[1 - side].push_back(std::move(*item));
    }
    const int64_t money = trade.sides[side].money;
    if (money > giver.character_stat().money) {
      return fail(MiniRoomLeaveReason::kTradeFail, "offer money gone");
    }
  }
  for (size_t side = 0; side < 2; ++side) {
    const character::CharacterData& receiver = users[side]->character_data();
    const auto plan = inventory::PlanPlaceMany(receiver, incoming[side]);
    if (!plan) {
      return fail(plan.error() == inventory::InventoryError::kOnlyItem
                      ? MiniRoomLeaveReason::kOnlyItem
                      : MiniRoomLeaveReason::kTradeFail,
                  "no room for the items");
    }
    const int64_t gain = AfterTradeFee(trade.sides[1 - side].money);
    const int64_t loss = trade.sides[side].money;
    if (receiver.character_stat().money - loss + gain > constants::kMaxMoney) {
      return fail(MiniRoomLeaveReason::kTradeFail, "money cap");
    }
    if (users[side]->inventory().available_item_sns() <
        incoming[1 - side].size()) {
      return fail(MiniRoomLeaveReason::kTradeFail, "no serials");
    }
  }
  std::array<std::vector<inventory::InventoryItem>, 2> moved;
  for (size_t side = 0; side < 2; ++side) {
    for (const auto& offer : trade.sides[side].items) {
      if (!offer) {
        continue;
      }
      if (auto taken =
              users[side]->mini_room().TakeHeldItem(*offer, offer->count)) {
        item::ClearStorableAfterTrade(taken->item);
        moved[1 - side].push_back(std::move(*taken));
      }
    }
    trade.sides[side].items = {};
  }
  for (size_t side = 0; side < 2; ++side) {
    user::User& receiver = *users[side];
    if (!receiver.mini_room().PlaceItems(moved[side], false)) {
      util::LogError("[MiniRoom] trade {} could not place items for {}",
                     room.sn(), receiver.character_id());
    }
  }
  for (size_t side = 0; side < 2; ++side) {
    const int64_t money = trade.sides[side].money;
    if (money == 0) {
      continue;
    }
    character::CharacterData& giver_data =
        users[side]->mutable_character_data();
    if (const auto left = TradeMoneyLeft(giver_data, unix_now)) {
      const int32_t day = DayNumber(unix_now);
      const int64_t used = giver_data.trade_money_day() == day
                               ? giver_data.trade_money_today()
                               : 0;
      giver_data.set_trade_money(day, used + money);
    }
  }
  for (size_t side = 0; side < 2; ++side) {
    const int64_t delta =
        AfterTradeFee(trade.sides[1 - side].money) - trade.sides[side].money;
    if (delta != 0 && !users[side]->inventory().IncMoney(delta, false)) {
      util::LogError("[MiniRoom] trade {} could not move {} mesos for {}",
                     room.sn(), delta, users[side]->character_id());
    }
  }
  for (uint8_t slot = 0; slot < 2; ++slot) {
    users[slot]->socket().SendPacket(packets::Leave(
        static_cast<uint8_t>(1 - slot), MiniRoomLeaveReason::kTradeDone));
    users[slot]->mini_room().set_mini_room_sn(0);
  }
  const field::ObjectId sn = room.sn();
  util::LogInfo("[MiniRoom] trade {} done between {} and {}", sn,
                users[0]->character_id(), users[1]->character_id());
  MiniRoomSave save;
  save.shard_key = std::min(users[0]->character_id(), users[1]->character_id());
  save.character_ids = {users[0]->character_id(), users[1]->character_id()};
  save.character_count = 2;
  rooms_.Erase(sn);
  return save;
}

}  // namespace lonems::game::mini_room
