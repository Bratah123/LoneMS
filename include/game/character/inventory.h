#ifndef LONEMS_GAME_CHARACTER_INVENTORY_H_
#define LONEMS_GAME_CHARACTER_INVENTORY_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "game/item/item_slot.h"

namespace lonems::game::character {

// CharacterData::GetItem(nTI, nPOS) 0x4AC0D0: aaItemSlot is indexed by nTI.
enum class InventoryType : uint8_t {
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

struct InventoryItem {
  int16_t position = 0;
  int64_t sn = 0;
  item::ItemSlot item;
};

class Inventory {
 public:
  [[nodiscard]] uint8_t slot_count() const { return slot_count_; }
  [[nodiscard]] std::span<const InventoryItem> items() const { return items_; }
  [[nodiscard]] const InventoryItem* Find(int16_t position) const;

  void set_slot_count(uint8_t slot_count) { slot_count_ = slot_count; }
  void Put(InventoryItem item);

 private:
  uint8_t slot_count_ = 0;
  std::vector<InventoryItem> items_;
};

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_INVENTORY_H_
