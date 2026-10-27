#include "game/character/inventory.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace lonems::game::character {

const InventoryItem* Inventory::Find(const int16_t position) const {
  const std::optional<size_t> index = IndexOf(position);
  return index ? &items_[*index] : nullptr;
}

void Inventory::set_slot_count(const uint8_t slot_count) {
  slot_count_ = slot_count;
  bag_.assign(size_t{slot_count} + 1, kEmptySlot);
  sparse_.clear();
  for (size_t index = 0; index < items_.size(); ++index) {
    Link(items_[index].position, index);
  }
}

void Inventory::Put(InventoryItem item) {
  if (const std::optional<size_t> index = IndexOf(item.position)) {
    items_[*index] = std::move(item);
    return;
  }
  const int16_t position = item.position;
  items_.push_back(std::move(item));
  Link(position, items_.size() - 1);
}

bool Inventory::Remove(const int16_t position) {
  const std::optional<size_t> index = IndexOf(position);
  if (!index) {
    return false;
  }
  Unlink(position);
  const size_t last = items_.size() - 1;
  if (*index != last) {
    items_[*index] = std::move(items_[last]);
    Link(items_[*index].position, *index);
  }
  items_.pop_back();
  return true;
}

std::optional<size_t> Inventory::IndexOf(const int16_t position) const {
  if (InBag(position)) {
    const uint16_t slot = bag_[static_cast<size_t>(position)];
    return slot != kEmptySlot ? std::optional<size_t>(slot - 1) : std::nullopt;
  }
  const auto found =
      std::ranges::lower_bound(sparse_, position, {}, &SparseSlot::position);
  return found != sparse_.end() && found->position == position
             ? std::optional<size_t>(found->index)
             : std::nullopt;
}

void Inventory::Link(const int16_t position, const size_t index) {
  if (InBag(position)) {
    bag_[static_cast<size_t>(position)] = static_cast<uint16_t>(index + 1);
    return;
  }
  const auto found =
      std::ranges::lower_bound(sparse_, position, {}, &SparseSlot::position);
  if (found != sparse_.end() && found->position == position) {
    found->index = static_cast<uint16_t>(index);
    return;
  }
  sparse_.insert(found,
                 {.position = position, .index = static_cast<uint16_t>(index)});
}

void Inventory::Unlink(const int16_t position) {
  if (InBag(position)) {
    bag_[static_cast<size_t>(position)] = kEmptySlot;
    return;
  }
  const auto found =
      std::ranges::lower_bound(sparse_, position, {}, &SparseSlot::position);
  if (found != sparse_.end() && found->position == position) {
    sparse_.erase(found);
  }
}

}  // namespace lonems::game::character
