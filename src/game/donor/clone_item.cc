#include "game/donor/clone_item.h"

#include <algorithm>
#include <chrono>
#include <limits>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>

#include "game/character/timed_record.h"
#include "game/donor/donor.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/item_info.h"

namespace lonems::game::donor {
namespace {

constexpr auto kColaTab = inventory::InventoryType::kConsume;
constexpr std::string_view kCloneSodaTitle = "Clone Soda";
constexpr int64_t kPermanentClone = std::numeric_limits<int64_t>::max();

int64_t CloneDeadline(const inventory::InventoryItem& slot) {
  const auto expiry = item::Base(slot.item).date_expire;
  return expiry == 0 ? kPermanentClone : expiry;
}

int64_t LegacyCloneLease(const user::User& user) {
  return character::GetTimedRecord(user.character_data().records(), "clone",
                                   character::TimedRecordPeriod::kLifetime,
                                   std::chrono::system_clock::now());
}

void ClearLegacyCloneLease(user::User& user) {
  auto& records = user.mutable_character_data().mutable_records().timed_records;
  if (std::erase_if(records, [](const auto& row) {
        return row.record_key.view() == "clone";
      }) != 0) {
    user.MarkDirty();
  }
}

void CloneMessage(user::User& user, const std::string_view message) {
  user.socket().SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem, message));
}

const inventory::InventoryItem* FindRentalCan(const user::User& user) {
  const inventory::InventoryItem* best = nullptr;
  const auto& bag = user.character_data().inventory(kColaTab);
  bag.ForEachItem([&](const inventory::InventoryItem& slot) {
    if (slot.position > 0 &&
        std::cmp_less_equal(slot.position, bag.slot_count()) &&
        IsCloneSoda(slot) &&
        (best == nullptr || CloneDeadline(*best) < CloneDeadline(slot))) {
      best = &slot;
    }
  });
  return best;
}

bool DeliverCloneCan(user::User& user, const inventory::InventoryItem* existing,
                     const int64_t deadline,
                     const user::ExchangePoints points) {
  const int64_t expiry = deadline == kPermanentClone ? 0 : deadline;
  auto& inventory = user.mutable_character_data().mutable_inventory(kColaTab);
  if (existing != nullptr) {
    if (inventory.held(existing->position) != 0) {
      return false;
    }
    auto updated = *existing;
    std::get<item::ItemSlotBundle>(updated.item).base.date_expire = expiry;
    inventory::InventoryChange change;
    if (!change.Push({.type = inventory::InventoryOperationType::kAdd,
                      .tab = kColaTab,
                      .position = updated.position,
                      .value = 1,
                      .item_id = kCloneSoda,
                      .date_expire = expiry,
                      .client_only = true}) ||
        user.inventory().ExchangeItems({}, 0, false, points)) {
      return false;
    }
    if (user.donor().clone_item.active_serial == existing->sn &&
        item::Base(existing->item).IsExpired(util::NowUnixMillis())) {
      user.donor().clone_item.active_serial = 0;
    }
    inventory.Put(std::move(updated));
    user.inventory().ApplyInventoryChange(change, false);
    return true;
  }
  const auto* source = wz::ItemInfo::Get().GetItem(kCloneSoda);
  if (source == nullptr) {
    return false;
  }
  auto can = item::MakeItem(*source, kCloneSoda, 1, 0, expiry);
  auto& bundle = std::get<item::ItemSlotBundle>(can);
  bundle.title = kCloneSodaTitle;
  const auto change = inventory::PlanPlace(user.character_data(), can);
  if (!change) {
    return false;
  }
  const auto world = user.character_data().world_id();
  if (user.account().vote_point() < -points.vote_point ||
      user.account().donation_point(world) < -points.donation_point) {
    return false;
  }
  const bool new_charge =
      (points.vote_point != 0 &&
       !user.account().CanAppendCharge(db::CashCurrency::kVotePoint, 0,
                                       points.vote_point)) ||
      (points.donation_point != 0 &&
       !user.account().CanAppendCharge(db::CashCurrency::kDonationPoint, world,
                                       points.donation_point));
  if (user.inventory().available_item_sns() <
      1U + static_cast<unsigned>(new_charge)) {
    return false;
  }
  const auto serial = user.inventory().TakeSerialNumber();
  if (!serial || user.inventory().ExchangeItems({}, 0, false, points)) {
    return false;
  }
  bundle.sn = *serial;
  const inventory::InventoryItem placed{.sn = *serial, .item = std::move(can)};
  user.inventory().ApplyInventoryChange(*change, false, nullptr,
                                        std::span(&placed, 1));
  return true;
}

bool ConvertCloneLease(user::User& user, const int64_t now) {
  const int64_t lease = LegacyCloneLease(user);
  if (lease == 0) {
    return true;
  }
  if (lease > now) {
    const auto* existing = FindRentalCan(user);
    if ((existing == nullptr || CloneDeadline(*existing) < lease) &&
        !DeliverCloneCan(user, existing, lease, {})) {
      return false;
    }
    CloneMessage(user,
                 "Your Clone rental is now a Maple Cola. Double-click the can "
                 "in your Use inventory to summon or dismiss your clone.");
  }
  ClearLegacyCloneLease(user);
  return true;
}

}  // namespace

bool IsCloneSoda(const item::ItemSlotBundle& bundle) {
  return bundle.base.item_id == kCloneSoda && bundle.number == 1 &&
         bundle.title == kCloneSodaTitle;
}

bool IsCloneSoda(const inventory::InventoryItem& slot) {
  const auto* can = std::get_if<item::ItemSlotBundle>(&slot.item);
  return slot.sn > 0 && can != nullptr && IsCloneSoda(*can);
}

bool IsCloneSodaAt(const user::User& user, const int16_t position) {
  const auto& bag = user.character_data().inventory(kColaTab);
  const auto* slot = bag.Find(position);
  return position > 0 && std::cmp_less_equal(position, bag.slot_count()) &&
         slot != nullptr && IsCloneSoda(*slot);
}

int64_t CloneRentalExpiry(const user::User& user) {
  const auto* can = FindRentalCan(user);
  return std::max(LegacyCloneLease(user),
                  can == nullptr ? int64_t{0} : CloneDeadline(*can));
}

bool BuyCloneSoda(user::User& user, const int32_t price, const int32_t minutes,
                  const bool vote_points) {
  if (price <= 0 || minutes <= 0 || minutes > 525600) {
    return false;
  }
  const int64_t now = util::NowUnixMillis();
  const int64_t lease = LegacyCloneLease(user);
  const auto* can = FindRentalCan(user);
  const auto start =
      std::max({now, lease, can == nullptr ? int64_t{0} : CloneDeadline(*can)});
  const int64_t duration = minutes * util::kMillisPerMinute;
  if (start > kPermanentClone - duration ||
      !DeliverCloneCan(user, can, start + duration,
                       {.vote_point = vote_points ? -price : 0,
                        .donation_point = vote_points ? 0 : -price})) {
    return false;
  }
  if (lease != 0) {
    ClearLegacyCloneLease(user);
  }
  user.donor().clone_item.migration_pending = false;
  return true;
}

void ToggleCloneSoda(user::User& user, const int16_t position) {
  const auto& bag = user.character_data().inventory(kColaTab);
  const auto* slot = bag.Find(position);
  if (!IsCloneSodaAt(user, position) || slot == nullptr || slot->sn <= 0 ||
      item::Base(slot->item).IsExpired(util::NowUnixMillis()) ||
      bag.held(position) != 0 || user.field() == nullptr || user.dead()) {
    CloneMessage(user,
                 "Your clone needs an available, unexpired rental can and a "
                 "living character.");
    return;
  }
  auto& state = user.donor();
  const bool summon = state.clone_item.active_serial == 0 ||
                      state.clone_until <= util::NowUnixMillis();
  state.clone_item.active_serial = summon ? slot->sn : 0;
  state.clone_item.active_position = summon ? position : 0;
  state.clone_until = summon ? CloneDeadline(*slot) : 0;
  Refresh(user);
  if (summon && state.clone_id == 0) {
    CloneMessage(
        user,
        "Clone enabled. Your class shadow takes priority while it is active.");
  } else {
    CloneMessage(user, summon ? "Clone summoned." : "Clone dismissed.");
  }
}

void UpdateCloneInventory(user::User& user) {
  auto& state = user.donor();
  const auto& bag = user.character_data().inventory(kColaTab);
  int64_t until = 0;
  state.clone_item.next_expiry = 0;
  bag.ForEachItem([&](const inventory::InventoryItem& slot) {
    if (slot.position <= 0 ||
        !std::cmp_less_equal(slot.position, bag.slot_count()) ||
        !IsCloneSoda(slot)) {
      return;
    }
    const int64_t expiry = item::Base(slot.item).date_expire;
    if (expiry != 0 && (state.clone_item.next_expiry == 0 ||
                        expiry < state.clone_item.next_expiry)) {
      state.clone_item.next_expiry = expiry;
    }
    if (slot.sn == state.clone_item.active_serial &&
        bag.held(slot.position) == 0) {
      until = CloneDeadline(slot);
      state.clone_item.active_position = slot.position;
    }
  });
  state.clone_until = until;
  if (until == 0) {
    state.clone_item.active_serial = 0;
    state.clone_item.active_position = 0;
  }
}

void RefreshCloneItem(user::User& user, const int64_t now) {
  auto& state = user.donor().clone_item;
  const bool was_pending = state.migration_pending;
  state.migration_pending = !ConvertCloneLease(user, now);
  if (state.migration_pending && !was_pending) {
    CloneMessage(user,
                 "Your Clone rental is saved. Free a slot in your Use "
                 "inventory to receive the Maple Cola.");
  }
  UpdateCloneInventory(user);
}

void UpdateCloneItem(user::User& user, const int64_t now,
                     const std::chrono::steady_clock::time_point clock) {
  auto& state = user.donor().clone_item;
  if (state.migration_pending && clock >= state.next_migration) {
    state.migration_pending = !ConvertCloneLease(user, now);
    state.next_migration = clock + std::chrono::seconds(30);
  }
  if (state.next_expiry == 0 || state.next_expiry > now) {
    return;
  }
  const auto& bag = user.character_data().inventory(kColaTab);
  inventory::InventoryChange change;
  bool held = false;
  bag.ForEachItem([&](const inventory::InventoryItem& slot) {
    if (slot.position > 0 && IsCloneSoda(slot) &&
        item::Base(slot.item).IsExpired(now)) {
      if (bag.held(slot.position) != 0) {
        held = true;
      } else {
        std::ignore =
            change.Push({.type = inventory::InventoryOperationType::kRemove,
                         .tab = kColaTab,
                         .position = slot.position,
                         .item_id = kCloneSoda});
      }
    }
  });
  if (!change.empty()) {
    user.inventory().ApplyInventoryChange(change, false);
  } else {
    UpdateCloneInventory(user);
  }
  if (held) {
    state.next_expiry = now + util::kMillisPerSecond;
  }
}

}  // namespace lonems::game::donor
