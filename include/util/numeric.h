#ifndef LONEMS_UTIL_NUMERIC_H_
#define LONEMS_UTIL_NUMERIC_H_

#include <algorithm>
#include <cstdint>

namespace lonems::util {

inline constexpr double kBytesPerMiB = 1024.0 * 1024.0;

// INT32_MIN / INT32_MAX, since windows.h defines min and max as macros
[[nodiscard]] constexpr int32_t ClampToInt32(const int64_t value) {
  return static_cast<int32_t>(std::clamp<int64_t>(value, INT32_MIN, INT32_MAX));
}

[[nodiscard]] constexpr double BytesToMiB(const uint64_t bytes) {
  return static_cast<double>(bytes) / kBytesPerMiB;
}

}  // namespace lonems::util

#endif  // LONEMS_UTIL_NUMERIC_H_
