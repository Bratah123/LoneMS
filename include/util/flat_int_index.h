#ifndef LONEMS_UTIL_FLAT_INT_INDEX_H_
#define LONEMS_UTIL_FLAT_INT_INDEX_H_

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <ranges>
#include <vector>

namespace lonems::util {

class FlatIntIndex {
 public:
  static constexpr uint32_t kNotFound = UINT32_MAX;

  template <std::ranges::random_access_range R, typename Proj = std::identity>
  void Build(const R& values, Proj proj = {}) {
    slots_.clear();
    mask_ = 0;
    empty_key_index_ = 0;
    has_empty_key_ = false;
    const size_t count = std::ranges::size(values);
    if (count == 0) {
      return;
    }
    const size_t target = std::max<size_t>(((count * 5) + 2) / 3, 2);
    const size_t capacity = std::bit_ceil(target);
    slots_.assign(capacity, Slot{});
    mask_ = static_cast<uint32_t>(capacity - 1);
    for (size_t i = 0; i < count; ++i) {
      const int32_t key = static_cast<int32_t>(std::invoke(proj, values[i]));
      const auto index = static_cast<uint32_t>(i);
      if (key == kEmptyKey) [[unlikely]] {
        if (!has_empty_key_) {
          has_empty_key_ = true;
          empty_key_index_ = index;
        }
        continue;
      }
      uint32_t pos = Hash(key) & mask_;
      while (slots_[pos].key != kEmptyKey && slots_[pos].key != key) {
        pos = (pos + 1) & mask_;
      }
      if (slots_[pos].key == kEmptyKey) {
        slots_[pos] = {.key = key, .index = index};
      }
    }
  }

  [[nodiscard]] uint32_t Find(int32_t key) const noexcept {
    if (slots_.empty()) {
      return kNotFound;
    }
    if (key == kEmptyKey) [[unlikely]] {
      return has_empty_key_ ? empty_key_index_ : kNotFound;
    }
    uint32_t pos = Hash(key) & mask_;
    while (true) {
      const Slot& slot = slots_[pos];
      if (slot.key == key) {
        return slot.index;
      }
      if (slot.key == kEmptyKey) {
        return kNotFound;
      }
      pos = (pos + 1) & mask_;
    }
  }

  template <typename T>
  [[nodiscard]] const T* Lookup(const std::vector<T>& values,
                                int32_t key) const noexcept {
    const uint32_t index = Find(key);
    return index != kNotFound ? &values[index] : nullptr;
  }

 private:
  static constexpr int32_t kEmptyKey = static_cast<int32_t>(0x80000000U);

  struct Slot {
    int32_t key = kEmptyKey;
    uint32_t index = 0;
  };

  [[nodiscard]] static uint32_t Hash(int32_t key) noexcept {
    uint32_t h = static_cast<uint32_t>(key);
    h = (h ^ (h >> 16)) * 0x45D9F3BU;
    h ^= h >> 16;
    return h;
  }

  std::vector<Slot> slots_;
  uint32_t mask_ = 0;
  uint32_t empty_key_index_ = 0;
  bool has_empty_key_ = false;
};

}  // namespace lonems::util

#endif  // LONEMS_UTIL_FLAT_INT_INDEX_H_
