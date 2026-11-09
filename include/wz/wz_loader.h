#ifndef LONEMS_WZ_WZ_LOADER_H_
#define LONEMS_WZ_WZ_LOADER_H_

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace lonems::wz {

// An item's type is id / 1000000, and 1 is an equip
inline constexpr int32_t kItemTypeDivisor = 1'000'000;
inline constexpr int32_t kEquipItemType = 1;
inline constexpr int32_t kItemCategoryDivisor = 10'000;

struct Range {
  size_t offset = 0;
  size_t count = 0;
};

template <typename T>
[[nodiscard]] std::span<const T> Slice(const std::vector<T>& values,
                                       const Range& range) {
  return std::span(values).subspan(range.offset, range.count);
}

template <typename T, typename Key>
[[nodiscard]] const T* FindSorted(const std::vector<T>& values,
                                  const int32_t id, Key key) {
  const auto found = std::ranges::lower_bound(values, id, {}, key);
  return found != values.end() && std::invoke(key, *found) == id ? &*found
                                                                 : nullptr;
}

}  // namespace lonems::wz

#endif  // LONEMS_WZ_WZ_LOADER_H_
