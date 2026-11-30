#include "game/mini_room/shop/shop.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/constants/character/level_constants.h"
#include "game/constants/social/mini_room_constants.h"
#include "game/field/field.h"
#include "game/field/pool/employee_pool.h"
#include "game/field/pool/mini_room_pool.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/mini_room/mini_room.h"
#include "net/packets/mini_room/mini_room_packet.h"
#include "net/packets/mini_room/shop/shop_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/social/user_mini_room.h"
#include "user/user.h"
#include "util/ascii.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/item_info.h"

namespace lonems::game::mini_room {

namespace {

constexpr int64_t kTaxDivisor = 10'000;

namespace packets = net::packets::mini_room;
using constants::MiniRoomEnterResult;
using constants::MiniRoomLeaveReason;
using constants::ShopBuyResult;
using constants::WithdrawAllResult;

// FindPortal_Visible skips Map.wz pt 0, 1 and 10, which draw no portal
constexpr std::array<int32_t, 3> kInvisiblePortalTypes = {0, 1, 10};
// CUser::OnMiniRoomBalloon 0x1434180 spec loads PSSkin/%d, permit % 5140000
constexpr int32_t kPersonalShopSkinModulo = 5'140'000;
// CEmployee::SetBalloon 0x6FEFA0 loads 050300%02d/skin
constexpr int32_t kEntrustedShopSkinModulo = 100;

[[nodiscard]] int64_t Distance2(const int32_t ax, const int32_t ay,
                                const int32_t bx, const int32_t by) {
  const int64_t dx = int64_t{ax} - bx;
  const int64_t dy = int64_t{ay} - by;
  return (dx * dx) + (dy * dy);
}

[[nodiscard]] bool IsValidListName(const std::string_view name) {
  return name.size() >= constants::kMinBlackListNameLength &&
         name.size() <= constants::kMaxBlackListNameLength;
}

void EditNameList(std::vector<std::string>& names, const std::string_view name,
                  const bool add) {
  const auto found = std::ranges::find_if(names, [&](const std::string& entry) {
    return util::EqualsIgnoreCase(entry, name);
  });
  if (!add) {
    if (found != names.end()) {
      names.erase(found);
    }
    return;
  }
  if (found == names.end() && names.size() < constants::kMaxShopBlackList) {
    names.emplace_back(name);
  }
}

[[nodiscard]] std::optional<inventory::InventoryType> ItemTab(
    const int32_t item_id) {
  return item::GetInventoryType(item_id);
}

[[nodiscard]] bool IsOverLowLevelBuyLimit(const user::User& buyer,
                                          const int64_t cost) {
  return buyer.character_data().character_stat().level <=
             constants::kTradeMoneyLimitLevel &&
         cost > constants::kLowLevelShopBuyLimit;
}

}  // namespace

int64_t GetPersonalShopTax(const int64_t total) {
  size_t tier = 0;
  while (tier < constants::kShopTaxThresholds.size() &&
         total >= constants::kShopTaxThresholds[tier]) {
    ++tier;
  }
  return total * constants::kShopTaxPerTenThousand[tier] / kTaxDivisor;
}

bool HoldsRemoteShopControl(const character::CharacterData& character,
                            const RemoteShopControl& control,
                            const int64_t now) {
  const inventory::InventoryItem* slot =
      character.inventory(inventory::InventoryType::kCash)
          .Find(control.position);
  if (slot == nullptr) {
    return false;
  }
  const item::ItemSlotBase& base = item::Base(slot->item);
  return item::ItemSubType(base.item_id) ==
             constants::kRemoteShopControllerType &&
         base.cash_item_sn == control.cash_item_sn && !base.IsExpired(now);
}

int64_t GetStoreBankDays(const int64_t closed_at, const int64_t now) {
  if (closed_at <= 0 || now <= closed_at) {
    return 0;
  }
  return (now - closed_at) / constants::kMillisPerDay;
}

int64_t GetStoreBankFee(const int64_t worth, const int64_t closed_at,
                        const int64_t now) {
  const int64_t days =
      GetStoreBankDays(closed_at, now) - constants::kStoreBankFreeDays;
  if (days <= 0 || worth <= 0) {
    return 0;
  }
  const int64_t percent = std::min(days * constants::kStoreBankFeePercentPerDay,
                                   constants::kStoreBankMaxFeePercent);
  return worth / util::kPercent * percent;
}

const MiniRoom* MiniRoomPool::FindEntrusted(const uint32_t employer_id) const {
  for (const MiniRoom& room : rooms_.objects()) {
    const EntrustedShop* shop = room.entrusted_shop();
    if (shop != nullptr && shop->employer_id == employer_id) {
      return &room;
    }
  }
  return nullptr;
}

const MiniRoom* MiniRoomPool::FindEntrustedOfAccount(
    const uint32_t account_id) const {
  for (const MiniRoom& room : rooms_.objects()) {
    const EntrustedShop* shop = room.entrusted_shop();
    if (shop != nullptr && shop->account_id == account_id) {
      return &room;
    }
  }
  return nullptr;
}

void MiniRoomPool::StartManage(MiniRoom& room, user::User& user,
                               const MiniRoomClock::time_point now) {
  if (room.user(kOwnerSlot) != 0) {
    RefuseEnter(user, MiniRoomEnterResult::kBusy, "already managed");
    return;
  }
  for (uint8_t slot = 1; slot < room.max_users(); ++slot) {
    if (room.user(slot) != 0) {
      RemoveFromRoom(room, slot, MiniRoomLeaveReason::kStartManage, true);
    }
  }
  Join(room, user, kOwnerSlot, now);
  util::LogDebug("[MiniRoom] {} manages Hired Merchant {}{}",
                 user.character_id(), room.sn(),
                 user.field() == &field_ ? "" : " remotely");
}

void MiniRoomPool::OnRemoteEnter(user::User& user, const field::ObjectId sn,
                                 const MiniRoomClock::time_point now) {
  if (user.mini_room().mini_room_sn() != 0) {
    RefuseEnter(user, MiniRoomEnterResult::kBusy, "already in a room");
    return;
  }
  MiniRoom* room = rooms_.Find(sn);
  const EntrustedShop* shop =
      room != nullptr ? room->entrusted_shop() : nullptr;
  if (shop == nullptr || shop->account_id != user.account_id() ||
      shop->state != EntrustedShopState::kOpen) {
    RefuseEnter(user, MiniRoomEnterResult::kNoRoom, "no merchant to manage");
    return;
  }
  if (user.field() == nullptr || !CanUseRoomIn(user, *user.field())) {
    RefuseEnter(user,
                user.character_data().character_stat().hp <= 0
                    ? MiniRoomEnterResult::kDead
                    : MiniRoomEnterResult::kBusy,
                "not free to manage");
    return;
  }
  StartManage(*room, user, now);
}

void MiniRoomPool::EndRemoteManage(user::User& user) {
  uint8_t slot = 0;
  MiniRoom* room = RoomOf(user, &slot);
  if (room == nullptr || room->entrusted_shop() == nullptr ||
      slot != kOwnerSlot) {
    return;
  }
  user.socket().SendPacket(
      packets::Leave(kOwnerSlot, MiniRoomLeaveReason::kEndManage));
  EndManage(*room);
  util::LogDebug("[MiniRoom] {} stopped managing {} remotely",
                 user.character_id(), room->sn());
}

void MiniRoomPool::OnCheckSsn2Enter(user::User& user,
                                    const field::ObjectId sn) {
  const MiniRoom* room = rooms_.Find(sn);
  const EntrustedShop* shop =
      room != nullptr ? room->entrusted_shop() : nullptr;
  if (user.mini_room().mini_room_sn() != 0) {
    util::LogDebug("[MiniRoom] {} re-entered {} while in a room",
                   user.character_id(), sn);
    return;
  }
  if (shop == nullptr || shop->account_id != user.account_id()) {
    RefuseEnter(user, MiniRoomEnterResult::kNoRoom, "no merchant to manage");
    return;
  }
  user.socket().SendPacket(packets::CheckSsn2Enter(room->type(), sn));
}

bool MiniRoomPool::IsShopTooClose(const int16_t x, const int16_t y) const {
  const int64_t limit =
      int64_t{constants::kMinShopDistance} * constants::kMinShopDistance;
  return std::ranges::any_of(rooms_.objects(), [&](const MiniRoom& room) {
    return room.IsShop() && Distance2(x, y, room.x(), room.y()) < limit;
  });
}

void MiniRoomPool::OnCreateShop(user::User& user,
                                const ShopCreateRequest& request,
                                const MiniRoomClock::time_point now) {
  const bool entrusted = request.type == MiniRoomType::kEntrustedShop;
  const bool permit = entrusted && user.mini_room().TakeEntrustedShopPermit(
                                       request.position, request.item_id);
  if (!CanUseRoom(user)) {
    RefuseEnter(user, MiniRoomEnterResult::kBusy, "not free to open a shop");
    return;
  }
  const wz::FieldTemplate& field = field_.field_template();
  if (!entrusted && field.personal_shop() == 0) {
    RefuseEnter(user, MiniRoomEnterResult::kNotAvailableFieldPersonalShop,
                "no personalShop here");
    return;
  }
  if (entrusted && field.entrusted_shop() == 0) {
    RefuseEnter(user, MiniRoomEnterResult::kNotAvailableFieldEntrustedShop,
                "no entrustedShop here");
    return;
  }
  const inventory::InventoryItem* slot =
      user.character_data()
          .inventory(inventory::InventoryType::kCash)
          .Find(request.position);
  const int32_t family = entrusted ? constants::kEntrustedShopPermitType
                                   : constants::kPersonalShopPermitType;
  if (slot == nullptr || item::Base(slot->item).item_id != request.item_id ||
      item::ItemSubType(request.item_id) != family || (entrusted && !permit)) {
    RefuseEnter(user, MiniRoomEnterResult::kPermissionDenied, "no permit");
    return;
  }
  if (request.title.empty() ||
      request.title.size() > constants::kMaxMiniRoomTitleLength) {
    RefuseEnter(user, MiniRoomEnterResult::kPermissionDenied, "title");
    return;
  }
  const user::FieldPosition& position = user.position();
  if (IsShopTooClose(position.x, position.y)) {
    RefuseEnter(user, MiniRoomEnterResult::kExistMiniRoom, "too close");
    return;
  }
  if (entrusted) {
    if (user.character_data().character_stat().level <
        constants::kEntrustedShopMinLevel) {
      RefuseEnter(user, MiniRoomEnterResult::kPermissionDenied, "level");
      return;
    }
    const int64_t limit = int64_t{constants::kMinShopPortalDistance} *
                          constants::kMinShopPortalDistance;
    for (const wz::Portal& portal : field.portals()) {
      if (std::ranges::find(kInvisiblePortalTypes, portal.type) ==
              kInvisiblePortalTypes.end() &&
          Distance2(position.x, position.y, portal.x, portal.y) < limit) {
        RefuseEnter(user, MiniRoomEnterResult::kNearPortal, "near a portal");
        return;
      }
    }
    for (const MiniRoom& room : rooms_.objects()) {
      const EntrustedShop* shop = room.entrusted_shop();
      if (shop != nullptr && shop->account_id == user.account_id()) {
        RefuseEnter(user, MiniRoomEnterResult::kExistMiniRoom, "has one");
        return;
      }
    }
  }
  MiniRoomDetail detail = PersonalShop{};
  auto spec = static_cast<uint8_t>(request.item_id % kPersonalShopSkinModulo);
  if (entrusted) {
    const wz::ItemTemplate* source =
        wz::ItemInfo::Get().GetItem(request.item_id);
    EntrustedShop shop;
    shop.account_id = user.account_id();
    shop.world_id = user.character_data().world_id();
    shop.employer_id = user.character_id();
    shop.employer_name = std::string(NameOf(user));
    shop.template_id = request.item_id;
    shop.foothold = static_cast<int16_t>(position.foothold);
    if (source != nullptr &&
        source->info_ints().Has(wz::ItemInfoInt::kSlotMax)) {
      shop.slot_count = static_cast<uint8_t>(
          std::clamp<int32_t>(source->slot_max(), 1, constants::kMaxShopItems));
    }
    detail = std::move(shop);
    spec = static_cast<uint8_t>(request.item_id % kEntrustedShopSkinModulo);
  }
  MiniRoom room(request.type, constants::kShopMaxUsers, std::move(detail));
  const field::ObjectId sn = rooms_.Insert(std::move(room));
  MiniRoom* created = rooms_.Find(sn);
  created->set_sn(sn);
  created->set_title(request.title);
  created->set_spec(spec);
  created->set_position(position.x, position.y);
  Join(*created, user, kOwnerSlot, now);
  util::LogDebug("[MiniRoom] {} created shop {} type {}", user.character_id(),
                 sn, std::to_underlying(request.type));
}

void MiniRoomPool::RefuseShop(user::User& user, const MiniRoom* room,
                              const std::string_view reason) {
  util::LogDebug("[MiniRoom] {} shop request refused: {}", user.character_id(),
                 reason);
  if (room != nullptr && room->IsShop()) {
    user.socket().SendPacket(packets::ShopRefresh(*room, true));
    return;
  }
  user.inventory().ApplyInventoryChange({}, true);
}

void MiniRoomPool::SendRefresh(const MiniRoom& room,
                               const user::User* unlock) const {
  const net::OutPacket plain = packets::ShopRefresh(room, false);
  for (uint8_t slot = 0; slot < room.max_users(); ++slot) {
    user::User* member = UserAt(room, slot);
    if (member == nullptr) {
      continue;
    }
    if (member == unlock) {
      member->socket().SendPacket(packets::ShopRefresh(room, true));
    } else {
      member->socket().SendPacket(plain);
    }
  }
}

void MiniRoomPool::OnShopRefused(user::User& user) {
  RefuseShop(user, RoomOf(user), "purchase listings are not supported");
}

std::optional<MiniRoomSave> MiniRoomPool::OnShopPutItem(
    user::User& user, const ShopPutItemRequest& request,
    const MiniRoomClock::time_point now) {
  (void)now;
  MiniRoom* room = RoomOf(user);
  if (room == nullptr || !room->IsShop() ||
      room->user(kOwnerSlot) != user.character_id()) {
    RefuseShop(user, room, "not the owner");
    return std::nullopt;
  }
  PersonalShop* personal = room->personal_shop();
  EntrustedShop* entrusted = room->entrusted_shop();
  if (personal != nullptr && room->open()) {
    RefuseShop(user, room, "the shop is already open");
    return std::nullopt;
  }
  size_t listed = entrusted != nullptr ? entrusted->items.size() : 0;
  if (personal != nullptr) {
    listed = personal->items.size();
  } else if (entrusted->state == EntrustedShopState::kPreparing) {
    listed = entrusted->preparing.size();
  }
  const size_t slots = personal != nullptr ? constants::kPersonalShopSlotCount
                                           : entrusted->slot_count;
  if (listed >= slots) {
    RefuseShop(user, room, "no free listing");
    return std::nullopt;
  }
  if (request.tab < inventory::InventoryType::kEquip ||
      request.tab > inventory::InventoryType::kEtc) {
    RefuseShop(user, room, "bad tab");
    return std::nullopt;
  }
  const character::CharacterData& character = user.character_data();
  const inventory::Inventory& inventory = character.inventory(request.tab);
  const inventory::InventoryItem* slot = inventory.Find(request.position);
  if (request.position < 1 ||
      std::cmp_greater(request.position, inventory.slot_count()) ||
      slot == nullptr || inventory.held(request.position) != 0) {
    RefuseShop(user, room, "no free item there");
    return std::nullopt;
  }
  const item::ItemSlotBase& base = item::Base(slot->item);
  const auto* bundle = std::get_if<item::ItemSlotBundle>(&slot->item);
  const int32_t number = bundle != nullptr ? bundle->number : 1;
  const int64_t total = int64_t{request.bundles} * request.per_bundle;
  const int64_t unix_now = util::NowUnixMillis();
  if (!item::CanTrade(slot->item, character) || base.IsExpired(unix_now)) {
    user.socket().SendPacket(packets::ShopTradeRestraintItem());
    RefuseShop(user, room, "not tradable");
    return std::nullopt;
  }
  const bool whole_only =
      bundle == nullptr || item::IsRechargeableItem(base.item_id);
  if (request.bundles == 0 || request.per_bundle == 0 || total > number ||
      (whole_only && (request.bundles != 1 || total != number)) ||
      request.price <= 0 || request.price > constants::kMaxMoney ||
      request.price * request.bundles > constants::kMaxMoney) {
    RefuseShop(user, room, "bad bundles or price");
    return std::nullopt;
  }
  const HeldOffer held{.tab = request.tab,
                       .position = request.position,
                       .sn = slot->sn,
                       .item_id = base.item_id,
                       .count = static_cast<int32_t>(total)};
  std::optional<item::ItemSlot> shown =
      OfferedItem(character, held, request.per_bundle);
  if (!shown) {
    RefuseShop(user, room, "item gone");
    return std::nullopt;
  }
  const ShopItem listing{.held = held,
                         .item = std::move(*shown),
                         .bundles = request.bundles,
                         .per_bundle = request.per_bundle,
                         .price = request.price};
  if (personal != nullptr ||
      entrusted->state == EntrustedShopState::kPreparing) {
    user.mini_room().HoldItem(request.tab, request.position, held.count);
    (personal != nullptr ? personal->items : entrusted->preparing)
        .push_back(listing);
    SendRefresh(*room, &user);
    return std::nullopt;
  }
  std::optional<inventory::InventoryItem> taken;
  user.mini_room().HoldItem(request.tab, request.position, held.count);
  taken = user.mini_room().TakeHeldItem(held, held.count);
  if (!taken) {
    user.mini_room().ReleaseHeldItems(std::span(&held, 1), false);
    RefuseShop(user, room, "could not take the item");
    return std::nullopt;
  }
  entrusted->items.push_back({.item = std::move(*taken),
                              .bundles = request.bundles,
                              .per_bundle = request.per_bundle,
                              .price = request.price});
  SendRefresh(*room, &user);
  MiniRoomSave save;
  save.shard_key = entrusted->account_id;
  save.character_ids[0] = user.character_id();
  save.character_count = 1;
  save.shop = SnapshotEntrustedShop(*room);
  return save;
}

std::optional<MiniRoomSave> MiniRoomPool::OnShopBuyItem(
    user::User& buyer, const uint8_t index, const uint16_t bundles,
    const MiniRoomClock::time_point now) {
  uint8_t slot = 0;
  MiniRoom* room = RoomOf(buyer, &slot);
  if (room == nullptr || !room->IsShop() || !room->open()) {
    RefuseShop(buyer, room, "no open shop");
    return std::nullopt;
  }
  if (slot == kOwnerSlot || !buyer.mini_room().TryMiniRoomRequest(now)) {
    buyer.socket().SendPacket(packets::ShopBuyResult(ShopBuyResult::kUnable));
    RefuseShop(buyer, room, "the owner cannot buy");
    return std::nullopt;
  }
  if (room->personal_shop() != nullptr) {
    return BuyPersonalShopItem(*room, buyer, index, bundles);
  }
  return BuyEntrustedShopItem(*room, buyer, index, bundles);
}

std::optional<MiniRoomSave> MiniRoomPool::BuyPersonalShopItem(
    MiniRoom& room, user::User& buyer, const uint8_t index,
    const uint16_t bundles) {
  PersonalShop& shop = *room.personal_shop();
  user::User* owner = UserAt(room, kOwnerSlot);
  const auto refuse = [&](const ShopBuyResult result,
                          const std::string_view reason) {
    buyer.socket().SendPacket(packets::ShopBuyResult(result));
    RefuseShop(buyer, &room, reason);
    return std::nullopt;
  };
  if (owner == nullptr || index >= shop.items.size()) {
    return refuse(ShopBuyResult::kNoStock, "no such row");
  }
  ShopItem& listing = shop.items[index];
  if (bundles == 0 || bundles > listing.bundles) {
    return refuse(ShopBuyResult::kNoStock, "not enough bundles");
  }
  const int64_t cost = listing.price * bundles;
  const int64_t income = cost - GetPersonalShopTax(cost);
  if (IsOverLowLevelBuyLimit(buyer, cost)) {
    return refuse(ShopBuyResult::kTradeMoneyLimit, "low level buy limit");
  }
  if (cost > buyer.character_data().character_stat().money) {
    return refuse(ShopBuyResult::kNoMoney, "buyer money");
  }
  if (owner->character_data().character_stat().money + income >
      constants::kMaxMoney) {
    return refuse(ShopBuyResult::kOverPrice, "owner money cap");
  }
  const int32_t take = int32_t{bundles} * listing.per_bundle;
  const std::optional<item::ItemSlot> bought =
      OfferedItem(owner->character_data(), listing.held, take);
  if (!bought || !IsOfferIntact(owner->character_data(), listing.held,
                                util::NowUnixMillis())) {
    return refuse(ShopBuyResult::kInvalidData, "listing changed");
  }
  const auto plan =
      inventory::PlanPlaceMany(buyer.character_data(), std::span(&*bought, 1));
  if (!plan) {
    return refuse(plan.error() == inventory::InventoryError::kOnlyItem
                      ? ShopBuyResult::kOnlyItem
                      : ShopBuyResult::kNoSlot,
                  "buyer inventory");
  }
  std::optional<inventory::InventoryItem> taken =
      owner->mini_room().TakeHeldItem(listing.held, take);
  if (!taken) {
    return refuse(ShopBuyResult::kUnable, "take failed");
  }
  listing.held.count -= take;
  listing.bundles = static_cast<uint16_t>(listing.bundles - bundles);
  PublishShop(room);
  item::ClearStorableAfterTrade(taken->item);
  std::ignore = buyer.mini_room().PlaceItems(std::span(&*taken, 1), false);
  std::ignore = buyer.inventory().IncMoney(-cost, false);
  std::ignore = owner->inventory().IncMoney(income, false);
  buyer.socket().SendPacket(packets::ShopBuyResult(ShopBuyResult::kSuccess));
  owner->socket().SendPacket(
      packets::ShopSoldItem(index, bundles, NameOf(buyer)));
  SendRefresh(room, &buyer);
  util::LogInfo("[MiniRoom] {} bought {} x{} from {} for {}",
                buyer.character_id(), listing.held.item_id, take,
                owner->character_id(), cost);
  MiniRoomSave save;
  save.shard_key = std::min(buyer.character_id(), owner->character_id());
  save.character_ids = {buyer.character_id(), owner->character_id()};
  save.character_count = 2;
  if (std::ranges::all_of(
          shop.items, [](const ShopItem& item) { return item.bundles == 0; })) {
    Destroy(room.sn(), MiniRoomLeaveReason::kNoMoreItem);
  }
  return save;
}

std::optional<MiniRoomSave> MiniRoomPool::BuyEntrustedShopItem(
    MiniRoom& room, user::User& buyer, const uint8_t index,
    const uint16_t bundles) {
  EntrustedShop& shop = *room.entrusted_shop();
  const auto refuse = [&](const ShopBuyResult result,
                          const std::string_view reason) {
    buyer.socket().SendPacket(packets::ShopBuyResult(result));
    RefuseShop(buyer, &room, reason);
    return std::nullopt;
  };
  if (index >= shop.items.size()) {
    return refuse(ShopBuyResult::kNoStock, "no such row");
  }
  EntrustedShopItem& listing = shop.items[index];
  if (bundles == 0 || bundles > listing.bundles) {
    return refuse(ShopBuyResult::kNoStock, "not enough bundles");
  }
  const int64_t cost = listing.price * bundles;
  const int64_t income = cost - GetPersonalShopTax(cost);
  if (IsOverLowLevelBuyLimit(buyer, cost)) {
    return refuse(ShopBuyResult::kTradeMoneyLimit, "low level buy limit");
  }
  if (cost > buyer.character_data().character_stat().money) {
    return refuse(ShopBuyResult::kNoMoney, "buyer money");
  }
  if (shop.money + income > constants::kMaxMoney) {
    return refuse(ShopBuyResult::kOverPrice, "store money cap");
  }
  const int32_t take = int32_t{bundles} * listing.per_bundle;
  auto* stock = std::get_if<item::ItemSlotBundle>(&listing.item.item);
  const int32_t number = stock != nullptr ? stock->number : 1;
  inventory::InventoryItem bought = listing.item;
  item::ClearStorableAfterTrade(bought.item);
  const bool whole = take >= number;
  if (!whole) {
    if (buyer.inventory().available_item_sns() == 0) {
      return refuse(ShopBuyResult::kUnable, "no serials");
    }
    std::get<item::ItemSlotBundle>(bought.item).number =
        static_cast<uint16_t>(take);
  }
  const auto plan = inventory::PlanPlaceMany(buyer.character_data(),
                                             std::span(&bought.item, 1));
  if (!plan) {
    return refuse(plan.error() == inventory::InventoryError::kOnlyItem
                      ? ShopBuyResult::kOnlyItem
                      : ShopBuyResult::kNoSlot,
                  "buyer inventory");
  }
  if (!whole) {
    const std::optional<int64_t> sn = buyer.inventory().TakeSerialNumber();
    if (!sn) {
      return refuse(ShopBuyResult::kUnable, "no serials");
    }
    bought.sn = *sn;
    std::get<item::ItemSlotBundle>(bought.item).sn = *sn;
    stock->number = static_cast<uint16_t>(number - take);
  }
  listing.bundles = static_cast<uint16_t>(listing.bundles - bundles);
  PublishShop(room);
  shop.money += income;
  if (shop.sold.size() >= constants::kMaxEntrustedShopSold) {
    shop.sold.erase(shop.sold.begin());
  }
  shop.sold.push_back({.item_id = item::Base(bought.item).item_id,
                       .quantity = static_cast<uint16_t>(take),
                       .money = income,
                       .buyer = std::string(NameOf(buyer))});
  std::ignore = buyer.mini_room().PlaceItems(std::span(&bought, 1), false);
  std::ignore = buyer.inventory().IncMoney(-cost, false);
  buyer.socket().SendPacket(packets::ShopBuyResult(ShopBuyResult::kSuccess));
  SendRefresh(room, &buyer);
  util::LogInfo("[MiniRoom] {} bought {} x{} from Hired Merchant {} for {}",
                buyer.character_id(), item::Base(bought.item).item_id, take,
                shop.employer_id, cost);
  MiniRoomSave save;
  save.shard_key = shop.account_id;
  save.character_ids[0] = buyer.character_id();
  save.character_count = 1;
  save.shop = SnapshotEntrustedShop(room);
  return save;
}

std::optional<MiniRoomSave> MiniRoomPool::OnShopMoveItemToInventory(
    user::User& user, const uint16_t index,
    const MiniRoomClock::time_point now) {
  (void)now;
  MiniRoom* room = RoomOf(user);
  if (room == nullptr || !room->IsShop() ||
      room->user(kOwnerSlot) != user.character_id()) {
    RefuseShop(user, room, "not the owner");
    return std::nullopt;
  }
  std::vector<ShopItem>* held_list = nullptr;
  if (PersonalShop* personal = room->personal_shop()) {
    if (room->open()) {
      RefuseShop(user, room, "the shop is open");
      return std::nullopt;
    }
    held_list = &personal->items;
  } else if (EntrustedShop* shop = room->entrusted_shop();
             shop->state == EntrustedShopState::kPreparing) {
    held_list = &shop->preparing;
  }
  if (held_list != nullptr) {
    if (index >= held_list->size()) {
      RefuseShop(user, room, "no such row");
      return std::nullopt;
    }
    const HeldOffer held = (*held_list)[index].held;
    held_list->erase(held_list->begin() + index);
    user.socket().SendPacket(packets::ShopMoveItemToInventory(
        static_cast<uint8_t>(held_list->size()), index));
    user.mini_room().ReleaseHeldItems(std::span(&held, 1), true);
    return std::nullopt;
  }
  EntrustedShop& shop = *room->entrusted_shop();
  if (index >= shop.items.size()) {
    RefuseShop(user, room, "no such row");
    return std::nullopt;
  }
  if (shop.items[index].bundles != 0 &&
      !user.mini_room().PlaceItems(std::span(&shop.items[index].item, 1),
                                   true)) {
    RefuseShop(user, room, "no room in the inventory");
    return std::nullopt;
  }
  if (shop.items[index].bundles == 0) {
    user.inventory().ApplyInventoryChange({}, true);
  }
  shop.items.erase(shop.items.begin() + index);
  user.socket().SendPacket(packets::ShopMoveItemToInventory(
      static_cast<uint8_t>(shop.items.size()), index));
  MiniRoomSave save;
  save.shard_key = shop.account_id;
  save.character_ids[0] = user.character_id();
  save.character_count = 1;
  save.shop = SnapshotEntrustedShop(*room);
  return save;
}

void MiniRoomPool::OnShopBan(user::User& user, const uint8_t slot,
                             const std::string_view name,
                             const MiniRoomLeaveReason reason) {
  MiniRoom* room = RoomOf(user);
  PersonalShop* shop = room != nullptr ? room->personal_shop() : nullptr;
  if (shop == nullptr || room->user(kOwnerSlot) != user.character_id() ||
      slot == kOwnerSlot || slot >= room->max_users()) {
    return;
  }
  const user::User* target = UserAt(*room, slot);
  if (target == nullptr || !util::EqualsIgnoreCase(NameOf(*target), name)) {
    return;
  }
  if (reason == MiniRoomLeaveReason::kKicked) {
    EditNameList(shop->blacklist, name, true);
  }
  RemoveFromRoom(*room, slot, reason, true);
}

void MiniRoomPool::OnShopBlackList(user::User& user,
                                   const std::string_view name,
                                   const bool add) {
  MiniRoom* room = RoomOf(user);
  if (room == nullptr || room->user(kOwnerSlot) != user.character_id() ||
      !IsValidListName(name) || util::EqualsIgnoreCase(name, NameOf(user))) {
    return;
  }
  if (PersonalShop* shop = room->personal_shop()) {
    EditNameList(shop->blacklist, name, add);
  } else if (EntrustedShop* shop = room->entrusted_shop()) {
    EditNameList(shop->blacklist, name, add);
  }
}

void MiniRoomPool::OnShopSetTitle(user::User& user,
                                  const std::string_view title) {
  MiniRoom* room = RoomOf(user);
  if (room == nullptr || !room->IsShop() ||
      room->user(kOwnerSlot) != user.character_id() || title.empty() ||
      title.size() > constants::kMaxMiniRoomTitleLength) {
    return;
  }
  room->set_title(std::string(title));
  PublishShop(*room);
  UpdateBalloon(*room);
}

void MiniRoomPool::EndManage(MiniRoom& room) {
  if (user::User* owner = UserAt(room, kOwnerSlot)) {
    owner->mini_room().set_mini_room_sn(0);
  }
  room.SetUser(kOwnerSlot, 0);
  PublishShop(room);
  UpdateBalloon(room);
}

void MiniRoomPool::OnEntrustedGoOut(user::User& user) {
  MiniRoom* room = RoomOf(user);
  if (room == nullptr || room->entrusted_shop() == nullptr ||
      room->user(kOwnerSlot) != user.character_id() ||
      room->entrusted_shop()->state != EntrustedShopState::kOpen) {
    return;
  }
  EndManage(*room);
}

std::optional<MiniRoomSave> MiniRoomPool::OnEntrustedArrange(user::User& user) {
  MiniRoom* room = RoomOf(user);
  EntrustedShop* shop = room != nullptr ? room->entrusted_shop() : nullptr;
  if (shop == nullptr || room->user(kOwnerSlot) != user.character_id()) {
    return std::nullopt;
  }
  std::erase_if(shop->items, [](const EntrustedShopItem& item) {
    return item.bundles == 0;
  });
  user.socket().SendPacket(packets::EntrustedArrangeItem(shop->money));
  return std::nullopt;
}

std::optional<MiniRoomSave> MiniRoomPool::OnEntrustedWithdrawMoney(
    user::User& user) {
  MiniRoom* room = RoomOf(user);
  EntrustedShop* shop = room != nullptr ? room->entrusted_shop() : nullptr;
  if (shop == nullptr || room->user(kOwnerSlot) != user.character_id()) {
    return std::nullopt;
  }
  if (shop->money == 0 || !user.inventory().IncMoney(shop->money, false)) {
    user.socket().SendPacket(packets::EntrustedWithdrawMoney(shop->money));
    return std::nullopt;
  }
  shop->money = 0;
  user.socket().SendPacket(packets::EntrustedWithdrawMoney(shop->money));
  MiniRoomSave save;
  save.shard_key = shop->account_id;
  save.character_ids[0] = user.character_id();
  save.character_count = 1;
  save.shop = SnapshotEntrustedShop(*room);
  return save;
}

void MiniRoomPool::OnEntrustedVisitList(user::User& user) {
  MiniRoom* room = RoomOf(user);
  const EntrustedShop* shop =
      room != nullptr ? room->entrusted_shop() : nullptr;
  if (shop == nullptr || room->user(kOwnerSlot) != user.character_id()) {
    return;
  }
  user.socket().SendPacket(
      packets::EntrustedVisitList(shop->visits, util::NowUnixMillis()));
}

void MiniRoomPool::OnEntrustedBlackList(user::User& user) {
  MiniRoom* room = RoomOf(user);
  const EntrustedShop* shop =
      room != nullptr ? room->entrusted_shop() : nullptr;
  if (shop == nullptr || room->user(kOwnerSlot) != user.character_id()) {
    return;
  }
  user.socket().SendPacket(packets::EntrustedBlackList(shop->blacklist));
}

std::optional<MiniRoomSave> MiniRoomPool::OnEntrustedClose(
    user::User& user, const MiniRoomClock::time_point now) {
  (void)now;
  MiniRoom* room = RoomOf(user);
  EntrustedShop* shop = room != nullptr ? room->entrusted_shop() : nullptr;
  if (shop == nullptr || room->user(kOwnerSlot) != user.character_id()) {
    return std::nullopt;
  }
  if (shop->state == EntrustedShopState::kPreparing) {
    ReleaseHolds(*room, kOwnerSlot);
    room->SetUser(kOwnerSlot, 0);
    user.mini_room().set_mini_room_sn(0);
    user.socket().SendPacket(
        packets::EntrustedWithdrawAll(WithdrawAllResult::kClosed));
    Destroy(room->sn(), MiniRoomLeaveReason::kUserRequest);
    return std::nullopt;
  }
  WithdrawAllResult result = WithdrawAllResult::kSuccess;
  std::vector<EntrustedShopItem> kept;
  for (EntrustedShopItem& item : shop->items) {
    if (item.bundles == 0) {
      continue;
    }
    const auto plan = inventory::PlanPlaceMany(user.character_data(),
                                               std::span(&item.item.item, 1));
    if (!plan) {
      result = plan.error() == inventory::InventoryError::kOnlyItem
                   ? WithdrawAllResult::kOnlyItem
                   : WithdrawAllResult::kNoSlot;
      kept.push_back(std::move(item));
      continue;
    }
    std::ignore = user.mini_room().PlaceItems(std::span(&item.item, 1), false);
  }
  shop->items = std::move(kept);
  if (shop->money != 0) {
    if (user.inventory().IncMoney(shop->money, false)) {
      shop->money = 0;
    } else {
      result = WithdrawAllResult::kOverMoney;
    }
  }
  const bool empty = shop->items.empty() && shop->money == 0;
  shop->state = EntrustedShopState::kClosed;
  shop->closed_at = util::NowUnixMillis();
  room->SetUser(kOwnerSlot, 0);
  user.mini_room().set_mini_room_sn(0);
  user.socket().SendPacket(packets::EntrustedWithdrawAll(result));
  MiniRoomSave save;
  save.shard_key = shop->account_id;
  save.character_ids[0] = user.character_id();
  save.character_count = 1;
  save.shop = SnapshotEntrustedShop(*room);
  save.shop->remove = empty;
  util::LogInfo("[MiniRoom] {} closed Hired Merchant {} ({})",
                user.character_id(), room->sn(), std::to_underlying(result));
  RemoveEntrustedShop(*room, MiniRoomLeaveReason::kUserRequest);
  return save;
}

std::optional<MiniRoomSave> MiniRoomPool::OpenEntrustedShop(
    MiniRoom& room, user::User& owner, const MiniRoomClock::time_point now) {
  EntrustedShop& shop = *room.entrusted_shop();
  if (shop.state != EntrustedShopState::kPreparing || shop.preparing.empty()) {
    return std::nullopt;
  }
  const int64_t unix_now = util::NowUnixMillis();
  size_t splits = 0;
  for (const ShopItem& listing : shop.preparing) {
    if (!IsOfferIntact(owner.character_data(), listing.held, unix_now)) {
      util::LogDebug("[MiniRoom] {} merchant listing changed",
                     owner.character_id());
      Destroy(room.sn(), MiniRoomLeaveReason::kOpenTimeOver);
      return std::nullopt;
    }
    const inventory::InventoryItem* slot = owner.character_data()
                                               .inventory(listing.held.tab)
                                               .Find(listing.held.position);
    const auto* bundle = std::get_if<item::ItemSlotBundle>(&slot->item);
    splits += bundle != nullptr &&
                      std::cmp_greater(bundle->number, listing.held.count)
                  ? 1
                  : 0;
  }
  if (owner.inventory().available_item_sns() < splits) {
    Destroy(room.sn(), MiniRoomLeaveReason::kOpenTimeOver);
    return std::nullopt;
  }
  for (const ShopItem& listing : shop.preparing) {
    std::optional<inventory::InventoryItem> taken =
        owner.mini_room().TakeHeldItem(listing.held, listing.held.count);
    if (!taken) {
      continue;
    }
    shop.items.push_back({.item = std::move(*taken),
                          .bundles = listing.bundles,
                          .per_bundle = listing.per_bundle,
                          .price = listing.price});
  }
  shop.preparing.clear();
  shop.state = EntrustedShopState::kOpen;
  shop.opened_at = unix_now;
  room.SetUser(kOwnerSlot, 0);
  PublishShop(room);
  owner.mini_room().set_mini_room_sn(0);
  field_.employee_pool().Spawn({.employer_id = shop.employer_id,
                                .template_id = shop.template_id,
                                .x = room.x(),
                                .y = room.y(),
                                .foothold = shop.foothold,
                                .name = shop.employer_name,
                                .room_sn = room.sn()},
                               &room, field_.user_pool());
  entrusted_expiry_.emplace_back(room.sn(),
                                 now + constants::kEntrustedShopDuration);
  util::LogInfo("[MiniRoom] {} opened Hired Merchant {} with {} items",
                owner.character_id(), room.sn(), shop.items.size());
  MiniRoomSave save;
  save.shard_key = shop.account_id;
  save.character_ids[0] = owner.character_id();
  save.character_count = 1;
  save.shop = SnapshotEntrustedShop(room);
  save.shop->create = true;
  return save;
}

EntrustedShopSnapshot MiniRoomPool::SnapshotEntrustedShop(MiniRoom& room) {
  EntrustedShop& shop = *room.entrusted_shop();
  ++shop.save_seq;
  return EntrustedShopSnapshot{
      .rows = ToRows(shop, room, field_.channel_id(), field_.field_id()),
      .create = false,
      .remove = false};
}

void MiniRoomPool::RemoveEntrustedShop(MiniRoom& room,
                                       const MiniRoomLeaveReason reason) {
  const EntrustedShop& shop = *room.entrusted_shop();
  field_.employee_pool().Remove(shop.employer_id, field_.user_pool());
  Destroy(room.sn(), reason);
}

void MiniRoomPool::UpdateEntrustedShops(const MiniRoomClock::time_point now) {
  std::vector<field::ObjectId> expired;
  for (const auto& [sn, deadline] : entrusted_expiry_) {
    if (deadline <= now) {
      expired.push_back(sn);
    }
  }
  for (const field::ObjectId sn : expired) {
    if (MiniRoom* room = rooms_.Find(sn)) {
      util::LogInfo("[MiniRoom] Hired Merchant {} closed at its time", sn);
      RemoveEntrustedShop(*room, MiniRoomLeaveReason::kClosedTimeOver);
    }
  }
}

bool MiniRoomPool::has_entrusted_shops() const {
  return !entrusted_expiry_.empty();
}

std::optional<MiniRoomSave> MiniRoomPool::CloseEntrustedShop(
    const uint32_t employer_id, const MiniRoomLeaveReason reason) {
  for (MiniRoom& room : rooms_.objects()) {
    EntrustedShop* shop = room.entrusted_shop();
    if (shop == nullptr || shop->employer_id != employer_id ||
        shop->state != EntrustedShopState::kOpen) {
      continue;
    }
    shop->state = EntrustedShopState::kClosed;
    shop->closed_at = util::NowUnixMillis();
    MiniRoomSave save;
    save.shard_key = shop->account_id;
    save.shop = SnapshotEntrustedShop(room);
    RemoveEntrustedShop(room, reason);
    return save;
  }
  return std::nullopt;
}

db::EntrustedShopRows ToRows(const EntrustedShop& shop, const MiniRoom& room,
                             const uint8_t channel, const int32_t field_id) {
  db::EntrustedShopRows rows;
  rows.account_id = shop.account_id;
  rows.world_id = shop.world_id;
  db::EntrustedShopRow& row = rows.shop;
  row.employer_id = shop.employer_id;
  row.employer_name.assign(shop.employer_name);
  row.template_id = shop.template_id;
  row.title.assign(room.title());
  row.state = std::to_underlying(shop.state);
  row.channel = channel;
  row.field_id = field_id;
  row.x = room.x();
  row.y = room.y();
  row.fh = shop.foothold;
  row.money = shop.money;
  row.opened_at = shop.opened_at;
  row.closed_at = shop.closed_at;
  row.next_sold_seq = static_cast<int32_t>(shop.sold.size());
  row.save_seq = shop.save_seq;
  uint8_t slot = 0;
  for (const EntrustedShopItem& item : shop.items) {
    if (item.bundles == 0) {
      continue;
    }
    const std::optional<inventory::InventoryType> tab =
        ItemTab(item::Base(item.item.item).item_id);
    if (!tab) {
      continue;
    }
    inventory::InventoryItem stored = item.item;
    stored.position = slot;
    rows.items.push_back({.item = character::MakeItemRow(0, *tab, stored),
                          .slot = slot,
                          .bundles = item.bundles,
                          .per_bundle = item.per_bundle,
                          .price = item.price});
    ++slot;
  }
  int32_t seq = 0;
  for (const EntrustedShopSold& sold : shop.sold) {
    db::EntrustedShopSoldRow sold_row{.seq = seq++,
                                      .item_id = sold.item_id,
                                      .quantity = sold.quantity,
                                      .money = sold.money,
                                      .buyer = {}};
    sold_row.buyer.assign(sold.buyer);
    rows.sold.push_back(sold_row);
  }
  for (const std::string& name : shop.blacklist) {
    rows.blacklist.push_back(
        util::MakeFixedString<db::kCharacterNameLength>(name));
  }
  return rows;
}

EntrustedShop EntrustedShopFromRows(const db::EntrustedShopRows& rows) {
  EntrustedShop shop;
  shop.account_id = rows.account_id;
  shop.world_id = rows.world_id;
  shop.employer_id = rows.shop.employer_id;
  shop.employer_name = std::string(rows.shop.employer_name.view());
  shop.template_id = rows.shop.template_id;
  shop.state = static_cast<EntrustedShopState>(rows.shop.state);
  shop.money = rows.shop.money;
  shop.opened_at = rows.shop.opened_at;
  shop.closed_at = rows.shop.closed_at;
  shop.save_seq = rows.shop.save_seq;
  shop.foothold = rows.shop.fh;
  for (const db::EntrustedShopItemRow& row : rows.items) {
    shop.items.push_back({.item = character::MakeInventoryItem(row.item),
                          .bundles = row.bundles,
                          .per_bundle = row.per_bundle,
                          .price = row.price});
  }
  for (const db::EntrustedShopSoldRow& row : rows.sold) {
    shop.sold.push_back({.item_id = row.item_id,
                         .quantity = row.quantity,
                         .money = row.money,
                         .buyer = std::string(row.buyer.view())});
  }
  for (const auto& name : rows.blacklist) {
    shop.blacklist.emplace_back(name.view());
  }
  return shop;
}

}  // namespace lonems::game::mini_room
