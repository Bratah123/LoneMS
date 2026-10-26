#include "game/character/inventory.h"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace lonems::game::character {

const InventoryItem* Inventory::Find(int16_t position) const {
  const auto found =
      std::ranges::lower_bound(items_, position, {}, &InventoryItem::position);
  return found != items_.end() && found->position == position ? &*found
                                                              : nullptr;
}

void Inventory::Put(InventoryItem item) {
  const auto found = std::ranges::lower_bound(items_, item.position, {},
                                              &InventoryItem::position);
  if (found != items_.end() && found->position == item.position) {
    *found = std::move(item);
    return;
  }
  items_.insert(found, std::move(item));
}

}  // namespace lonems::game::character
