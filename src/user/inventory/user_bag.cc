#include <chrono>
#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/inventory/bag.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "net/packets/user/user_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/item_info.h"

namespace lonems::user {

namespace {

namespace inventory = game::inventory;
using inventory::InventoryType;

// The senders' 500 ms CanSendExclRequest less 100 ms of network jitter
constexpr auto kBagRequestInterval = std::chrono::milliseconds(400);

bool HasBags(const InventoryType tab) {
  return inventory::GetMaxBagIndex(tab) != 0;
}

}  // namespace

void UserInventory::OnBagItemUseRequest(
    const InventoryType tab, const int16_t position, const int32_t item_id,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogDebug("[Item] {} bag {} at {}/{} refused ({})",
                   user_.character_id(), item_id,
                   static_cast<int>(std::to_underlying(tab)), position, reason);
    ApplyInventoryChange({}, true);
  };
  if (now - last_bag_request_ < kBagRequestInterval) {
    refuse("too fast");
    return;
  }
  last_bag_request_ = now;
  if (!HasBags(tab) || !game::item::IsBagItem(item_id) ||
      game::item::GetInventoryType(item_id) != tab) {
    refuse("not a bag");
    return;
  }
  const inventory::Inventory& items = user_.character_data().inventory(tab);
  const inventory::InventoryItem* slot =
      position >= 1 && std::cmp_less_equal(position, items.slot_count())
          ? items.Find(position)
          : nullptr;
  const auto* bundle =
      slot != nullptr ? std::get_if<game::item::ItemSlotBundle>(&slot->item)
                      : nullptr;
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item_id);
  if (bundle == nullptr || bundle->base.item_id != item_id ||
      items.held(position) != 0 || source == nullptr ||
      !inventory::GetBagInfo(item_id)) {
    refuse("no such bag");
    return;
  }
  if (inventory::IsBagOpened(bundle->base)) {
    const auto bag_index = static_cast<uint8_t>(bundle->base.bag_index);
    const game::character::ItemBag* bag =
        inventory::GetBag(user_.character_data(), tab, bag_index);
    if (bag != nullptr && bag->bag_item_id == item_id) {
      ApplyInventoryChange({}, true);
      user_.socket().SendPacket(
          net::packets::user::BagItemUseResult(bag_index, item_id, false));
      return;
    }
  }
  const std::optional<uint8_t> bag_index =
      inventory::GetAvailableBagIndex(user_.character_data(), item_id);
  const inventory::InventoryItem* holder =
      bag_index ? inventory::FindOpenedBagItem(user_.character_data(), tab,
                                               *bag_index)
                : nullptr;
  if (!bag_index || (holder != nullptr && holder->position != position)) {
    refuse("no free bag index");
    return;
  }
  inventory::InventoryItem opened = *slot;
  auto& opened_bag = std::get<game::item::ItemSlotBundle>(opened.item);
  opened_bag.base.bag_index = *bag_index;
  game::item::BindWhenUsed(opened_bag, *source);
  inventory::InventoryChange resend;
  static_cast<void>(
      resend.Push({.type = inventory::InventoryOperationType::kAdd,
                   .tab = tab,
                   .position = position,
                   .value = opened_bag.number,
                   .item_id = item_id,
                   .date_expire = opened_bag.base.date_expire,
                   .client_only = true}));
  user_.mutable_character_data().mutable_inventory(tab).Put(std::move(opened));
  user_.mutable_character_data().mutable_records().item_bags.push_back(
      {.inventory_type = std::to_underlying(tab),
       .bag_index = *bag_index,
       .bag_item_id = item_id});
  util::LogDebug("[Item] {} opened bag {} at index {}", user_.character_id(),
                 item_id, *bag_index);
  ApplyInventoryChange(resend, true);
  user_.socket().SendPacket(
      net::packets::user::BagItemUseResult(*bag_index, item_id, true));
}

void UserInventory::OnPopOrPushBagItemRequest(
    const inventory::PopOrPushBagMode mode, const InventoryType tab,
    const int32_t bag_position, const int16_t position,
    const std::chrono::steady_clock::time_point now) {
  using inventory::PopOrPushBagMode;
  const auto refuse = [&](const std::string_view reason) {
    util::LogDebug("[Item] {} bag mode {} tab {} {} / {} refused ({})",
                   user_.character_id(), std::to_underlying(mode),
                   static_cast<int>(std::to_underlying(tab)), bag_position,
                   position, reason);
    ApplyInventoryChange({}, true);
  };
  if (now - last_bag_request_ < kBagRequestInterval) {
    refuse("too fast");
    return;
  }
  last_bag_request_ = now;
  if (!HasBags(tab)) {
    refuse("tab");
    return;
  }
  const inventory::Inventory& items = user_.character_data().inventory(tab);
  std::expected<inventory::InventoryChange, inventory::InventoryError> change =
      std::unexpected(inventory::InventoryError::kInvalidPosition);
  switch (mode) {
    case PopOrPushBagMode::kPushToBagSlot:
      if (const auto to = inventory::FromWireBagPosition(tab, bag_position)) {
        change = inventory::PlanPushInBag(user_.character_data(), tab, position,
                                          *to);
      }
      break;
    case PopOrPushBagMode::kPushToEmptyBagSlot: {
      const inventory::InventoryItem* slot = items.Find(position);
      const std::optional<int16_t> to =
          slot != nullptr ? inventory::FindPushInBagPosition(
                                user_.character_data(),
                                game::item::Base(slot->item).item_id)
                          : std::nullopt;
      if (to) {
        change = inventory::PlanPushInBag(user_.character_data(), tab, position,
                                          *to);
      }
      break;
    }
    case PopOrPushBagMode::kPopToSlot:
      if (const auto from = inventory::FromWireBagPosition(tab, bag_position)) {
        change = inventory::PlanPopFromBag(user_.character_data(), tab, *from,
                                           position);
      }
      break;
    case PopOrPushBagMode::kPopToEmptySlot:
      if (const auto from = inventory::FromWireBagPosition(tab, bag_position)) {
        change =
            inventory::PlanPopFromBag(user_.character_data(), tab, *from,
                                      inventory::FindEmptySlotPosition(items));
      }
      break;
    default:
      refuse("mode");
      return;
  }
  if (!change) {
    refuse("plan");
    return;
  }
  ApplyInventoryChange(*change, true);
}

void UserInventory::OnBagToBagItemRequest(
    const InventoryType tab, const int32_t from_bag_position,
    const int32_t to_bag_position,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogDebug("[Item] {} bag move tab {} {} -> {} refused ({})",
                   user_.character_id(),
                   static_cast<int>(std::to_underlying(tab)), from_bag_position,
                   to_bag_position, reason);
    ApplyInventoryChange({}, true);
  };
  if (now - last_bag_request_ < kBagRequestInterval) {
    refuse("too fast");
    return;
  }
  last_bag_request_ = now;
  const std::optional<int16_t> from =
      inventory::FromWireBagPosition(tab, from_bag_position);
  const std::optional<int16_t> to =
      inventory::FromWireBagPosition(tab, to_bag_position);
  if (!from || !to) {
    refuse("position");
    return;
  }
  const auto change =
      inventory::PlanBagToBag(user_.character_data(), tab, *from, *to);
  if (!change) {
    refuse("plan");
    return;
  }
  ApplyInventoryChange(*change, true);
}

void UserInventory::OnPourInBagToBagRequest(
    const InventoryType tab, const int32_t receive_bag_index,
    const int32_t send_bag_index,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogDebug("[Item] {} bag pour tab {} {} <- {} refused ({})",
                   user_.character_id(),
                   static_cast<int>(std::to_underlying(tab)), receive_bag_index,
                   send_bag_index, reason);
    ApplyInventoryChange({}, true);
  };
  if (now - last_bag_request_ < kBagRequestInterval) {
    refuse("too fast");
    return;
  }
  last_bag_request_ = now;
  const uint8_t bags = inventory::GetMaxBagIndex(tab);
  if (receive_bag_index < 0 ||
      std::cmp_greater_equal(receive_bag_index, bags) || send_bag_index < 0 ||
      std::cmp_greater_equal(send_bag_index, bags)) {
    refuse("bag index");
    return;
  }
  const auto change = inventory::PlanPourInBag(
      user_.character_data(), tab, static_cast<uint8_t>(receive_bag_index),
      static_cast<uint8_t>(send_bag_index));
  if (!change) {
    refuse("plan");
    return;
  }
  ApplyInventoryChange(*change, true);
}

void UserInventory::CloseBag(const InventoryType tab, const uint8_t bag_index) {
  const auto removed =
      std::erase_if(user_.mutable_character_data().mutable_records().item_bags,
                    [&](const game::character::ItemBag& bag) {
                      return bag.inventory_type == std::to_underlying(tab) &&
                             bag.bag_index == bag_index;
                    });
  if (removed != 0) {
    util::LogDebug("[Item] {} closed bag index {} of tab {}",
                   user_.character_id(), bag_index,
                   static_cast<int>(std::to_underlying(tab)));
  }
}

}  // namespace lonems::user
