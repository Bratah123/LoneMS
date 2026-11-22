#include "game/inventory/bag.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <expected>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "util/log.h"
#include "wz/item_info.h"

namespace lonems::game::inventory {

namespace {

// RegisterBagItem 0x947410 drops a slotCount or slotPerLine outside 3 to 12
constexpr int32_t kMinBagSlotCount = 3;
// is_coin_item 0x91FF70: id / 10000 431 and three single coins
constexpr int32_t kCoinItemSubType = 431;
constexpr std::array<int32_t, 3> kCoinItems = {4001254, 4001620, 4001623};
// GetNeededBagTypeByInputItemID 0x99A5C0: id / 10000 435 needs a picture bag
constexpr int32_t kPictureItemSubType = 435;
// GetNeededBagTypeByInputItemID 0x99A5C0: id / 10000 370 needs a nick bag
constexpr int32_t kNickItemSubType = 370;

[[nodiscard]] std::unexpected<InventoryError> RefuseBagRequest(
    const InventoryError error) {
  return std::unexpected(error);
}

// is_invalid_bagtype 0x91FE30
bool IsInvalidBagType(const int32_t type, const InventoryType tab) {
  if (tab == InventoryType::kInstall) {
    return type < kNickBagType || type > kChairBagType;
  }
  if (tab == InventoryType::kEtc) {
    return type < 1 || type > kPictureBagType;
  }
  return true;
}

// is_coin_item 0x91FF70
bool IsCoinItem(const int32_t item_id) {
  return item::ItemSubType(item_id) == kCoinItemSubType ||
         std::ranges::contains(kCoinItems, item_id);
}

// CItemInfo::IsAvailableBagIdx 0x93FA30
bool IsAvailableBagIndex(const int32_t type, const InventoryType tab,
                         const uint8_t index) {
  if (tab == InventoryType::kInstall) {
    if (type == kNickBagType) {
      return index == kNickBagIndex;
    }
    if (type == kChairBagType) {
      return index == kChairBagIndex;
    }
    return index < kInstallBagCount;
  }
  if (tab != InventoryType::kEtc) {
    return false;
  }
  if (type == kCoinBagType) {
    return index == kCoinBagIndex;
  }
  if (type == kPictureBagType) {
    return index == kPictureBagIndex;
  }
  return index < kCoinBagIndex;
}

bool InMainSlots(const Inventory& inventory, const int16_t position) {
  return position >= 1 && std::cmp_less_equal(position, inventory.slot_count());
}

// A bag position whose bag is opened and whose slot is inside slotCount
bool InOpenedBagSlots(const character::CharacterData& character,
                      const InventoryType tab, const int16_t position) {
  if (!IsBagPosition(position) || BagIndexOf(position) >= GetMaxBagIndex(tab)) {
    return false;
  }
  const character::ItemBag* bag = GetBag(character, tab, BagIndexOf(position));
  if (bag == nullptr ||
      FindOpenedBagItem(character, tab, BagIndexOf(position)) == nullptr) {
    return false;
  }
  const std::optional<BagInfo> info = GetBagInfo(bag->bag_item_id);
  return info && BagSlotOf(position) < info->slot_count;
}

int32_t BagSlotItemId(const Inventory& inventory, const int16_t position) {
  const InventoryItem* slot = inventory.Find(position);
  return slot != nullptr ? item::Base(slot->item).item_id : 0;
}

std::expected<InventoryChange, InventoryError> SingleOperation(
    const InventoryOperation& operation) {
  InventoryChange change;
  if (!change.Push(operation)) {
    return RefuseBagRequest(InventoryError::kTooManyOperations);
  }
  return change;
}

}  // namespace

uint8_t GetMaxBagIndex(const InventoryType tab) {
  switch (tab) {
    case InventoryType::kInstall:
      return kInstallBagCount;
    case InventoryType::kEtc:
      return kEtcBagCount;
    default:
      return 0;
  }
}

std::optional<int16_t> FromWireBagPosition(const InventoryType tab,
                                           const int32_t wire) {
  const uint8_t bags = GetMaxBagIndex(tab);
  if (bags == 0 || wire < kWireBagPositionFirst) {
    return std::nullopt;
  }
  const int32_t bag = (wire / kWireBagPositionStride) - 1;
  const int32_t slot = (wire % kWireBagPositionStride) - 1;
  if (std::cmp_greater_equal(bag, bags) || slot < 0 || slot >= kBagSlotCount) {
    return std::nullopt;
  }
  return BagItemPosition(static_cast<uint8_t>(bag), static_cast<int16_t>(slot));
}

int32_t ToWireBagPosition(const int16_t position) {
  return ((BagIndexOf(position) + 1) * kWireBagPositionStride) +
         BagSlotOf(position) + 1;
}

std::optional<BagInfo> GetBagInfo(const int32_t item_id) {
  if (!item::IsBagItem(item_id)) {
    return std::nullopt;
  }
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item_id);
  const std::optional<InventoryType> tab = item::GetInventoryType(item_id);
  if (source == nullptr || !tab) {
    return std::nullopt;
  }
  const int32_t slot_count = source->spec_slot_count();
  const int32_t slot_per_line = source->spec_slot_per_line();
  if (slot_count < kMinBagSlotCount || slot_count > kBagSlotCount ||
      IsInvalidBagType(source->spec_type_(), *tab) ||
      slot_per_line < kMinBagSlotCount || slot_per_line > kBagSlotCount) {
    return std::nullopt;
  }
  return BagInfo{.slot_count = static_cast<int16_t>(slot_count),
                 .type = source->spec_type_(),
                 .slot_per_line = static_cast<int16_t>(slot_per_line)};
}

bool IsBagOpened(const item::ItemSlotBase& base) {
  const std::optional<InventoryType> tab = item::GetInventoryType(base.item_id);
  return item::IsBagItem(base.item_id) && tab && base.bag_index >= 0 &&
         std::cmp_less(base.bag_index, GetMaxBagIndex(*tab));
}

const character::ItemBag* GetBag(const character::CharacterData& character,
                                 const InventoryType tab,
                                 const uint8_t bag_index) {
  const auto& bags = character.records().item_bags;
  const auto found =
      std::ranges::find_if(bags, [&](const character::ItemBag& bag) {
        return bag.inventory_type == std::to_underlying(tab) &&
               bag.bag_index == bag_index;
      });
  return found != bags.end() ? &*found : nullptr;
}

const InventoryItem* FindOpenedBagItem(
    const character::CharacterData& character, const InventoryType tab,
    const uint8_t bag_index) {
  return character.inventory(tab).FindIf([&](const InventoryItem& slot) {
    const item::ItemSlotBase& base = item::Base(slot.item);
    return IsBagOpened(base) && std::cmp_equal(base.bag_index, bag_index);
  });
}

std::optional<uint8_t> GetAvailableBagIndex(
    const character::CharacterData& character, const int32_t bag_item_id) {
  const std::optional<InventoryType> tab = item::GetInventoryType(bag_item_id);
  const std::optional<BagInfo> info = GetBagInfo(bag_item_id);
  if (!tab || !info) {
    return std::nullopt;
  }
  for (uint8_t index = 0; index < GetMaxBagIndex(*tab); ++index) {
    if (IsAvailableBagIndex(info->type, *tab, index) &&
        GetBag(character, *tab, index) == nullptr) {
      return index;
    }
  }
  return std::nullopt;
}

int32_t GetNeededBagType(const int32_t item_id, const InventoryType tab) {
  if (tab == InventoryType::kInstall) {
    if (item::ItemSubType(item_id) == kNickItemSubType) {
      return kNickBagType;
    }
    return item::IsPortableChairItem(item_id) ? kChairBagType : 0;
  }
  if (tab != InventoryType::kEtc) {
    return 0;
  }
  if (IsCoinItem(item_id)) {
    return kCoinBagType;
  }
  if (item::ItemSubType(item_id) == kPictureItemSubType) {
    return kPictureBagType;
  }
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item_id);
  return source != nullptr ? source->bag_type() : 0;
}

bool IsAblePushInBag(const character::CharacterData& character,
                     const int32_t item_id, const uint8_t bag_index,
                     const int16_t slot) {
  const std::optional<InventoryType> tab = item::GetInventoryType(item_id);
  if (!tab || bag_index >= GetMaxBagIndex(*tab) ||
      FindOpenedBagItem(character, *tab, bag_index) == nullptr) {
    return false;
  }
  const character::ItemBag* bag = GetBag(character, *tab, bag_index);
  if (bag == nullptr) {
    return false;
  }
  const std::optional<BagInfo> info = GetBagInfo(bag->bag_item_id);
  const int32_t needed = GetNeededBagType(item_id, *tab);
  return info && needed != 0 && info->type == needed && slot >= 0 &&
         slot < info->slot_count;
}

std::optional<int16_t> FindPushInBagPosition(
    const character::CharacterData& character, const int32_t item_id) {
  const std::optional<InventoryType> tab = item::GetInventoryType(item_id);
  if (!tab) {
    return std::nullopt;
  }
  const int32_t needed = GetNeededBagType(item_id, *tab);
  if (needed == 0) {
    return std::nullopt;
  }
  const Inventory& inventory = character.inventory(*tab);
  for (uint8_t index = 0; index < GetMaxBagIndex(*tab); ++index) {
    const character::ItemBag* bag = GetBag(character, *tab, index);
    if (bag == nullptr ||
        FindOpenedBagItem(character, *tab, index) == nullptr) {
      continue;
    }
    const std::optional<BagInfo> info = GetBagInfo(bag->bag_item_id);
    if (!info || info->type != needed) {
      continue;
    }
    for (int16_t slot = 0; slot < info->slot_count; ++slot) {
      if (inventory.Find(BagItemPosition(index, slot)) == nullptr) {
        return BagItemPosition(index, slot);
      }
    }
  }
  return std::nullopt;
}

PourInBagResult IsAblePourInBagToBag(const character::CharacterData& character,
                                     const InventoryType tab,
                                     const uint8_t receive_bag_index,
                                     const uint8_t send_bag_index) {
  const uint8_t bags = GetMaxBagIndex(tab);
  if (receive_bag_index >= bags || send_bag_index >= bags) {
    return PourInBagResult::kInvalid;
  }
  const character::ItemBag* receive = GetBag(character, tab, receive_bag_index);
  const character::ItemBag* send = GetBag(character, tab, send_bag_index);
  if (receive == nullptr || send == nullptr) {
    return PourInBagResult::kInvalid;
  }
  const std::optional<BagInfo> receive_info = GetBagInfo(receive->bag_item_id);
  const std::optional<BagInfo> send_info = GetBagInfo(send->bag_item_id);
  if (!receive_info || !send_info) {
    return PourInBagResult::kInvalid;
  }
  if (receive_bag_index == send_bag_index) {
    return PourInBagResult::kSameBag;
  }
  const Inventory& inventory = character.inventory(tab);
  int32_t sent = 0;
  for (int16_t slot = 0; slot < send_info->slot_count; ++slot) {
    if (inventory.Find(BagItemPosition(send_bag_index, slot)) != nullptr) {
      ++sent;
    }
  }
  int32_t empty = 0;
  for (int16_t slot = 0; slot < receive_info->slot_count; ++slot) {
    if (inventory.Find(BagItemPosition(receive_bag_index, slot)) == nullptr) {
      ++empty;
    }
  }
  if (sent <= 0) {
    return PourInBagResult::kSendBagEmpty;
  }
  if (sent > empty) {
    return PourInBagResult::kNotEnoughSlots;
  }
  for (int16_t slot = 0; slot < send_info->slot_count; ++slot) {
    const int32_t item_id =
        BagSlotItemId(inventory, BagItemPosition(send_bag_index, slot));
    if (item_id != 0 && GetNeededBagType(item_id, tab) != receive_info->type) {
      return PourInBagResult::kTypeMismatch;
    }
  }
  return PourInBagResult::kAble;
}

std::expected<InventoryChange, InventoryError> PlanPushInBag(
    const character::CharacterData& character, const InventoryType tab,
    const int16_t position, const int16_t bag_position) {
  const Inventory& inventory = character.inventory(tab);
  if (!InMainSlots(inventory, position) ||
      !InOpenedBagSlots(character, tab, bag_position)) {
    return RefuseBagRequest(InventoryError::kInvalidPosition);
  }
  const InventoryItem* slot = inventory.Find(position);
  if (slot == nullptr || inventory.held(position) != 0) {
    return RefuseBagRequest(InventoryError::kItemMismatch);
  }
  const int32_t item_id = item::Base(slot->item).item_id;
  if (item::GetInventoryType(item_id) != tab ||
      IsBagOpened(item::Base(slot->item)) ||
      !IsAblePushInBag(character, item_id, BagIndexOf(bag_position),
                       BagSlotOf(bag_position))) {
    return RefuseBagRequest(InventoryError::kNotSupported);
  }
  return SingleOperation({.type = InventoryOperationType::kUpdateBagPos,
                          .tab = tab,
                          .position = position,
                          .value = bag_position});
}

std::expected<InventoryChange, InventoryError> PlanPopFromBag(
    const character::CharacterData& character, const InventoryType tab,
    const int16_t bag_position, const int16_t position) {
  const Inventory& inventory = character.inventory(tab);
  if (!InMainSlots(inventory, position) || !IsBagPosition(bag_position) ||
      BagIndexOf(bag_position) >= GetMaxBagIndex(tab)) {
    return RefuseBagRequest(InventoryError::kInvalidPosition);
  }
  if (inventory.Find(bag_position) == nullptr) {
    return RefuseBagRequest(InventoryError::kItemMismatch);
  }
  if (const InventoryItem* occupant = inventory.Find(position)) {
    const int32_t item_id = item::Base(occupant->item).item_id;
    if (inventory.held(position) != 0 ||
        IsBagOpened(item::Base(occupant->item)) ||
        !IsAblePushInBag(character, item_id, BagIndexOf(bag_position),
                         BagSlotOf(bag_position))) {
      return RefuseBagRequest(InventoryError::kNotSupported);
    }
  }
  return SingleOperation({.type = InventoryOperationType::kUpdateBagPos,
                          .tab = tab,
                          .position = position,
                          .value = bag_position});
}

std::expected<InventoryChange, InventoryError> PlanBagToBag(
    const character::CharacterData& character, const InventoryType tab,
    const int16_t from_bag_position, const int16_t to_bag_position) {
  if (from_bag_position == to_bag_position ||
      !InOpenedBagSlots(character, tab, from_bag_position) ||
      !InOpenedBagSlots(character, tab, to_bag_position)) {
    return RefuseBagRequest(InventoryError::kInvalidPosition);
  }
  const Inventory& inventory = character.inventory(tab);
  const int32_t from_item_id = BagSlotItemId(inventory, from_bag_position);
  if (from_item_id == 0) {
    return RefuseBagRequest(InventoryError::kItemMismatch);
  }
  const int32_t to_item_id = BagSlotItemId(inventory, to_bag_position);
  if (!IsAblePushInBag(character, from_item_id, BagIndexOf(to_bag_position),
                       BagSlotOf(to_bag_position)) ||
      (to_item_id != 0 &&
       !IsAblePushInBag(character, to_item_id, BagIndexOf(from_bag_position),
                        BagSlotOf(from_bag_position)))) {
    return RefuseBagRequest(InventoryError::kNotSupported);
  }
  return SingleOperation({.type = InventoryOperationType::kBagToBag,
                          .tab = tab,
                          .position = from_bag_position,
                          .value = to_bag_position});
}

std::expected<InventoryChange, InventoryError> PlanPourInBag(
    const character::CharacterData& character, const InventoryType tab,
    const uint8_t receive_bag_index, const uint8_t send_bag_index) {
  if (IsAblePourInBagToBag(character, tab, receive_bag_index, send_bag_index) !=
      PourInBagResult::kAble) {
    return RefuseBagRequest(InventoryError::kNotSupported);
  }
  const Inventory& inventory = character.inventory(tab);
  const character::ItemBag* send = GetBag(character, tab, send_bag_index);
  const character::ItemBag* receive = GetBag(character, tab, receive_bag_index);
  const std::optional<BagInfo> send_info =
      send != nullptr ? GetBagInfo(send->bag_item_id) : std::nullopt;
  const std::optional<BagInfo> receive_info =
      receive != nullptr ? GetBagInfo(receive->bag_item_id) : std::nullopt;
  if (!send_info || !receive_info) {
    return RefuseBagRequest(InventoryError::kInvalidPosition);
  }
  InventoryChange change;
  int16_t receive_slot = 0;
  for (int16_t slot = 0; slot < send_info->slot_count; ++slot) {
    const int16_t from = BagItemPosition(send_bag_index, slot);
    if (inventory.Find(from) == nullptr) {
      continue;
    }
    while (receive_slot < receive_info->slot_count &&
           inventory.Find(BagItemPosition(receive_bag_index, receive_slot)) !=
               nullptr) {
      ++receive_slot;
    }
    if (receive_slot >= receive_info->slot_count) {
      return RefuseBagRequest(InventoryError::kInventoryFull);
    }
    if (!change.Push(
            {.type = InventoryOperationType::kBagToBag,
             .tab = tab,
             .position = from,
             .value = BagItemPosition(receive_bag_index, receive_slot++)})) {
      return RefuseBagRequest(InventoryError::kTooManyOperations);
    }
  }
  return change;
}

void CloseUnrecordedBags(character::CharacterData& character) {
  for (const InventoryType tab :
       {InventoryType::kInstall, InventoryType::kEtc}) {
    Inventory& items = character.mutable_inventory(tab);
    for (int16_t position = 1;
         std::cmp_less_equal(position, items.slot_count()); ++position) {
      const InventoryItem* slot = items.Find(position);
      if (slot == nullptr || !IsBagOpened(item::Base(slot->item))) {
        continue;
      }
      const item::ItemSlotBase& base = item::Base(slot->item);
      const auto bag_index = static_cast<uint8_t>(base.bag_index);
      const character::ItemBag* bag = GetBag(character, tab, bag_index);
      if (bag != nullptr && bag->bag_item_id == base.item_id &&
          FindOpenedBagItem(character, tab, bag_index) == slot) {
        continue;
      }
      InventoryItem closed = *slot;
      if (auto* bundle = std::get_if<item::ItemSlotBundle>(&closed.item)) {
        bundle->base.bag_index = item::kNoBagIndex;
        util::LogWarn("[Item] {} bag {} at {} had no bag record, closed",
                      character.character_stat().character_id,
                      bundle->base.item_id, position);
        items.Put(std::move(closed));
      }
    }
  }
  std::erase_if(
      character.mutable_records().item_bags,
      [&](const character::ItemBag& bag) {
        const auto tab = static_cast<InventoryType>(bag.inventory_type);
        if (GetMaxBagIndex(tab) == 0) {
          return true;
        }
        const InventoryItem* holder =
            FindOpenedBagItem(character, tab, bag.bag_index);
        if (holder != nullptr &&
            item::Base(holder->item).item_id == bag.bag_item_id) {
          return false;
        }
        const Inventory& items = character.inventory(tab);
        for (int16_t slot = 0; slot < kBagSlotCount; ++slot) {
          if (items.Find(BagItemPosition(bag.bag_index, slot)) != nullptr) {
            util::LogWarn("[Item] {} bag record {} of tab {} keeps its items",
                          character.character_stat().character_id,
                          bag.bag_index, bag.inventory_type);
            return false;
          }
        }
        return true;
      });
}

int16_t FindEmptySlotPosition(const Inventory& inventory) {
  for (int16_t position = 1;
       std::cmp_less_equal(position, inventory.slot_count()); ++position) {
    if (inventory.Find(position) == nullptr) {
      return position;
    }
  }
  return 0;
}

}  // namespace lonems::game::inventory
