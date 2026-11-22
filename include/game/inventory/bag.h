#ifndef LONEMS_GAME_INVENTORY_BAG_H_
#define LONEMS_GAME_INVENTORY_BAG_H_

#include <cstdint>
#include <expected>
#include <optional>

#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item_slot.h"

namespace lonems::game::character {
class CharacterData;
struct ItemBag;
}  // namespace lonems::game::character

namespace lonems::game::inventory {

// is_able_bagpos 0x6ACD40: the wire position of bag 0 slot 0
inline constexpr int32_t kWireBagPositionFirst = 101;
// get_bagidx_inbagpos_by_bagpos 0x6ACD80: bag = pos / 100 - 1
inline constexpr int32_t kWireBagPositionStride = 100;

// CItemInfo::IsAvailableBagIdx 0x93FA30 kInstall: the nick and chair bags
inline constexpr int32_t kNickBagType = 1;
inline constexpr int32_t kChairBagType = 2;
// CItemInfo::IsAvailableBagIdx 0x93FA30 kEtc: the coin and picture bags
inline constexpr int32_t kCoinBagType = 5;
inline constexpr int32_t kPictureBagType = 6;
// IsAvailableBagIdx 0x93FA30: the only index each typed bag opens at
inline constexpr uint8_t kNickBagIndex = 0;
inline constexpr uint8_t kChairBagIndex = 1;
inline constexpr uint8_t kCoinBagIndex = 4;
inline constexpr uint8_t kPictureBagIndex = 5;

// CWvsContext::SendPopOrPushBagItemToInven 0x16785D0 modes, by their callers
enum class PopOrPushBagMode : uint32_t {
  // CDraggableItem::PushItemInBag 0x6DDA80: a main slot onto a bag slot
  kPushToBagSlot = 0,
  // CDraggableItem::PopItemInBag 0x6DDE60: a bag slot onto a main slot
  kPopToSlot = 1,
  // CDraggableItem::PushItemInBag 0x6DDD10: no bag position on the wire
  kPushToEmptyBagSlot = 2,
  // CDraggableItem::PopItemInBag 0x6DE070: no main slot on the wire
  kPopToEmptySlot = 3,
};

// get_max_bag_index_by_TI 0x55A060: 2 for kInstall, 6 for kEtc, else 0
[[nodiscard]] uint8_t GetMaxBagIndex(InventoryType tab);

[[nodiscard]] constexpr bool IsBagPosition(const int16_t position) {
  return position >= kBagPositionBase;
}
[[nodiscard]] constexpr uint8_t BagIndexOf(const int16_t position) {
  return static_cast<uint8_t>((position - kBagPositionBase) /
                              kBagPositionStride);
}
[[nodiscard]] constexpr int16_t BagSlotOf(const int16_t position) {
  return static_cast<int16_t>((position - kBagPositionBase) %
                              kBagPositionStride);
}

// is_able_bagpos 0x6ACD40 and get_bagidx_inbagpos_by_bagpos 0x6ACD80
[[nodiscard]] std::optional<int16_t> FromWireBagPosition(InventoryType tab,
                                                         int32_t wire);
[[nodiscard]] int32_t ToWireBagPosition(int16_t position);

// CItemInfo::BAGINFO, which RegisterBagItem 0x947410 keeps only when valid
struct BagInfo {
  int16_t slot_count = 0;
  int32_t type = 0;
  int16_t slot_per_line = 0;
};

// CItemInfo::GetBagInfo 0x937BA0
[[nodiscard]] std::optional<BagInfo> GetBagInfo(int32_t item_id);

// GW_ItemSlotBase::IsBagOpened 0x55B840
[[nodiscard]] bool IsBagOpened(const item::ItemSlotBase& base);

// CharacterData::GetBag 0x6B9960: the BagData at an index
[[nodiscard]] const character::ItemBag* GetBag(
    const character::CharacterData& character, InventoryType tab,
    uint8_t bag_index);

// CharacterData::IsHaveBag 0x6C10C0: the main slot item opened at the index
[[nodiscard]] const InventoryItem* FindOpenedBagItem(
    const character::CharacterData& character, InventoryType tab,
    uint8_t bag_index);

// CharacterData::GetAvailableBagIndex 0x6B9B00
[[nodiscard]] std::optional<uint8_t> GetAvailableBagIndex(
    const character::CharacterData& character, int32_t bag_item_id);

// CItemInfo::GetNeededBagTypeByInputItemID 0x99A5C0, 0 when no bag takes it
[[nodiscard]] int32_t GetNeededBagType(int32_t item_id, InventoryType tab);

// CItemInfo::IsAblePushInBagUseDrag 0x99B5A0
[[nodiscard]] bool IsAblePushInBag(const character::CharacterData& character,
                                   int32_t item_id, uint8_t bag_index,
                                   int16_t slot);

// IsAblePushInBagAtEmptySlot 0x99B3A0: the empty bag slot an item goes to
[[nodiscard]] std::optional<int16_t> FindPushInBagPosition(
    const character::CharacterData& character, int32_t item_id);

// CItemInfo::IsAblePourInBagToBag 0x99B770 results
enum class PourInBagResult : uint8_t {
  kInvalid = 0,
  kSameBag = 1,
  kSendBagEmpty = 2,
  kNotEnoughSlots = 3,
  kTypeMismatch = 4,
  kAble = 5,
};

[[nodiscard]] PourInBagResult IsAblePourInBagToBag(
    const character::CharacterData& character, InventoryType tab,
    uint8_t receive_bag_index, uint8_t send_bag_index);

// CP 157 modes 0 and 2: one LP 42 op 5, swapping the bag slot's occupant
[[nodiscard]] std::expected<InventoryChange, InventoryError> PlanPushInBag(
    const character::CharacterData& character, InventoryType tab,
    int16_t position, int16_t bag_position);

// CP 157 modes 1 and 3: the same op 5, the main slot's occupant going in
[[nodiscard]] std::expected<InventoryChange, InventoryError> PlanPopFromBag(
    const character::CharacterData& character, InventoryType tab,
    int16_t bag_position, int16_t position);

// A move onto an empty bag slot, else a swap with its occupant
[[nodiscard]] std::expected<InventoryChange, InventoryError> PlanBagToBag(
    const character::CharacterData& character, InventoryType tab,
    int16_t from_bag_position, int16_t to_bag_position);

// Every item of the send bag into the receive bag's lowest empty slots
[[nodiscard]] std::expected<InventoryChange, InventoryError> PlanPourInBag(
    const character::CharacterData& character, InventoryType tab,
    uint8_t receive_bag_index, uint8_t send_bag_index);

// At load: a bag index needs its own BagData record, a record its bag item
void CloseUnrecordedBags(character::CharacterData& character);

// The lowest empty main slot, 0 when the tab is full
[[nodiscard]] int16_t FindEmptySlotPosition(const Inventory& inventory);

}  // namespace lonems::game::inventory

#endif  // LONEMS_GAME_INVENTORY_BAG_H_
