#ifndef LONEMS_GAME_FIELD_OBJECT_SLOTS_H_
#define LONEMS_GAME_FIELD_OBJECT_SLOTS_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace lonems::game::field {

using ObjectId = uint32_t;

// Map.wz life holds at most 200 mobs and 53 NPCs in one field
inline constexpr uint32_t kObjectSlotBits = 16;
inline constexpr uint32_t kObjectSlotMask = (1U << kObjectSlotBits) - 1;
inline constexpr uint32_t kObjectSlotCount = kObjectSlotMask + 1;
// LP 45 MobZoneState ends its id list at an id <= 0, so ids stay positive
inline constexpr uint32_t kObjectGenerationMask =
    (1U << (31 - kObjectSlotBits)) - 1;

// Dense objects with generational ids, so a stale id misses a reused slot
// A slot is retired at its last generation, so ids repeat only after 2^31
template <class T>
class ObjectSlots {
 public:
  void Reserve(const size_t count) {
    objects_.reserve(count);
    ids_.reserve(count);
  }

  ObjectId Insert(T object) {
    if (free_slots_.empty() && slots_.size() == kObjectSlotCount) {
      ReviveRetiredSlots();
    }
    uint32_t slot = 0;
    if (!free_slots_.empty()) {
      slot = free_slots_.back();
      free_slots_.pop_back();
    } else {
      slot = static_cast<uint32_t>(slots_.size());
      slots_.push_back(Slot{});
    }
    Slot& entry = slots_[slot];
    entry.generation = NextGeneration(entry.generation);
    entry.dense = static_cast<uint32_t>(objects_.size());
    const ObjectId id = MakeId(slot, entry.generation);
    objects_.push_back(std::move(object));
    ids_.push_back(id);
    return id;
  }

  static constexpr size_t kInvalidDenseIndex = static_cast<size_t>(-1);

  [[nodiscard]] T* Find(const ObjectId id) {
    const Slot* entry = Resolve(id);
    return entry == nullptr ? nullptr : &objects_[entry->dense];
  }

  [[nodiscard]] const T* Find(const ObjectId id) const {
    const Slot* entry = Resolve(id);
    return entry == nullptr ? nullptr : &objects_[entry->dense];
  }

  [[nodiscard]] size_t FindIndex(const ObjectId id) const {
    const Slot* entry = Resolve(id);
    return entry == nullptr ? kInvalidDenseIndex : entry->dense;
  }

  bool Erase(const ObjectId id) {
    Slot* entry = Resolve(id);
    if (entry == nullptr) {
      return false;
    }
    const uint32_t dense = entry->dense;
    const uint32_t last = static_cast<uint32_t>(objects_.size() - 1);
    if (dense != last) {
      objects_[dense] = std::move(objects_[last]);
      ids_[dense] = ids_[last];
      slots_[ids_[dense] & kObjectSlotMask].dense = dense;
    }
    objects_.pop_back();
    ids_.pop_back();
    entry->dense = kFreeSlot;
    if (entry->generation != kObjectGenerationMask) {
      free_slots_.push_back(id & kObjectSlotMask);
    }
    return true;
  }

  [[nodiscard]] std::span<T> objects() { return objects_; }
  [[nodiscard]] std::span<const T> objects() const { return objects_; }
  [[nodiscard]] std::span<const ObjectId> ids() const { return ids_; }
  [[nodiscard]] size_t size() const { return objects_.size(); }
  [[nodiscard]] bool empty() const { return objects_.empty(); }

 private:
  static constexpr uint32_t kFreeSlot = UINT32_MAX;

  struct Slot {
    uint32_t generation = 0;
    uint32_t dense = kFreeSlot;
  };

  static uint32_t NextGeneration(const uint32_t generation) {
    const uint32_t next = (generation + 1) & kObjectGenerationMask;
    return next == 0 ? 1 : next;
  }

  void ReviveRetiredSlots() {
    for (uint32_t slot = 0; slot < slots_.size(); ++slot) {
      if (slots_[slot].dense == kFreeSlot) {
        free_slots_.push_back(slot);
      }
    }
  }

  static ObjectId MakeId(const uint32_t slot, const uint32_t generation) {
    return (generation << kObjectSlotBits) | slot;
  }

  [[nodiscard]] Slot* Resolve(const ObjectId id) {
    return const_cast<Slot*>(std::as_const(*this).Resolve(id));
  }

  [[nodiscard]] const Slot* Resolve(const ObjectId id) const {
    const uint32_t slot = id & kObjectSlotMask;
    if (slot >= slots_.size()) {
      return nullptr;
    }
    const Slot& entry = slots_[slot];
    if (entry.dense == kFreeSlot ||
        entry.generation != (id >> kObjectSlotBits)) {
      return nullptr;
    }
    return &entry;
  }

  std::vector<T> objects_;
  std::vector<ObjectId> ids_;
  std::vector<Slot> slots_;
  std::vector<uint32_t> free_slots_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_OBJECT_SLOTS_H_
