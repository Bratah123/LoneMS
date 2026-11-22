#ifndef LONEMS_WZ_WZ_LOADER_H_
#define LONEMS_WZ_WZ_LOADER_H_

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "util/find.h"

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

}  // namespace lonems::wz

#endif  // LONEMS_WZ_WZ_LOADER_H_
