#ifndef LONEMS_GAME_CHARACTER_INVENTORY_H_
#define LONEMS_GAME_CHARACTER_INVENTORY_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "game/item/item_slot.h"

namespace lonems::game::character {

// CharacterData::GetItem(nTI, nPOS) 0x4AC0D0: aaItemSlot is indexed by nTI.
enum class InventoryType : uint8_t {
  kHeld = 0,
  kEquip = 1,
  kConsume = 2,
  kInstall = 3,
  kEtc = 4,
  kCash = 5,
};

inline constexpr size_t kInventoryTypeCount = 6;

// Equipped items sit in kEquip at negative positions: -part for aEquipped,
// -(100 + part) for aEquipped2 (cash), -position for NonBPEquip (1000-5201).
inline constexpr int16_t kCashEquipOffset = 100;
// NonBPEquip::Decode 0x6C4810 ranges: Zero beta parts 1500-1513.
inline constexpr int16_t kZeroPartFirst = 1500;
inline constexpr int16_t kZeroPartCount = 14;
// NonBPEquip::Decode ranges: totems 5000-5002.
inline constexpr int16_t kTotemFirst = 5000;
// NonBPEquip::Decode table 0x1AD9EB8 / 0x1AD9EDC: [first, end) per array.
inline constexpr std::array<int16_t, 9> kNonBpEquipFirst = {
    1000, 1100, 1200, 1300, 1400, 1500, 5100, 5000, 5200};
inline constexpr std::array<int16_t, 9> kNonBpEquipEnd = {
    1004, 1105, 1207, 1305, 1425, 1514, 5106, 5003, 5201};
// VirtualEquipInventory::Decode 0x6C2EB0: positions 20000-20023 (kEquip).
inline constexpr int16_t kVirtualEquipFirst = 20000;
inline constexpr int16_t kVirtualEquipEnd = 20024;
// sub_6C3020 table 0x1AD9F08: Commerci trade goods and VesselUI equipment.
inline constexpr std::array<int16_t, 2> kCommerceItemSlotFirst = {20001, 20049};
inline constexpr std::array<int16_t, 2> kCommerceItemSlotLast = {20048, 20051};
// Server layout of bag contents: position 10000 + bag * 100 + slot.
inline constexpr int16_t kBagPositionBase = 10000;
inline constexpr int16_t kBagPositionStride = 100;
// BagData::Decode 0x6C2D50 keeps slots 0-11.
inline constexpr int16_t kBagSlotCount = 12;
// Bag arrays per tab: aINSBagItemSlot[2] (kInstall), aETCBagItemSlot[6].
inline constexpr uint8_t kInstallBagCount = 2;
inline constexpr uint8_t kEtcBagCount = 6;
// Server layout of kHeld: ReturnEffectInfo and MemorialCubeInfo items.
inline constexpr int16_t kReturnEffectItemPosition = 1;
inline constexpr int16_t kMemorialCubeItemPosition = 2;

[[nodiscard]] constexpr int16_t BagItemPosition(uint8_t bag, int16_t slot) {
  return static_cast<int16_t>(kBagPositionBase + (bag * kBagPositionStride) +
                              slot);
}

struct InventoryItem {
  int16_t position = 0;
  int64_t sn = 0;
  item::ItemSlot item;
};

class Inventory {
 public:
  [[nodiscard]] uint8_t slot_count() const { return slot_count_; }
  [[nodiscard]] size_t size() const { return items_.size(); }
  [[nodiscard]] const InventoryItem* Find(int16_t position) const;

  void set_slot_count(uint8_t slot_count);
  void Reserve(size_t count) { items_.reserve(count); }
  void Put(InventoryItem item);
  bool Remove(int16_t position);

  template <typename Visit>
  void ForEachItem(const Visit& visit) const {
    auto sparse = sparse_.begin();
    for (; sparse != sparse_.end() && sparse->position < 1; ++sparse) {
      visit(items_[sparse->index]);
    }
    for (size_t position = 1; position < bag_.size(); ++position) {
      if (bag_[position] != kEmptySlot) {
        visit(items_[bag_[position] - 1]);
      }
    }
    for (; sparse != sparse_.end(); ++sparse) {
      visit(items_[sparse->index]);
    }
  }

 private:
  struct SparseSlot {
    int16_t position = 0;
    uint16_t index = 0;
  };

  static constexpr uint16_t kEmptySlot = 0;

  [[nodiscard]] bool InBag(int16_t position) const {
    return position >= 1 && std::cmp_less_equal(position, slot_count_);
  }
  [[nodiscard]] std::optional<size_t> IndexOf(int16_t position) const;
  void Link(int16_t position, size_t index);
  void Unlink(int16_t position);

  uint8_t slot_count_ = 0;
  std::vector<InventoryItem> items_;
  std::vector<uint16_t> bag_ = std::vector<uint16_t>(1, kEmptySlot);
  std::vector<SparseSlot> sparse_;
};

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_INVENTORY_H_
