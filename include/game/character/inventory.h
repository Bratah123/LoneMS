#ifndef LONEMS_GAME_CHARACTER_INVENTORY_H_
#define LONEMS_GAME_CHARACTER_INVENTORY_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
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
