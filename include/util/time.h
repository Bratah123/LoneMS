#ifndef LONEMS_UTIL_TIME_H_
#define LONEMS_UTIL_TIME_H_

#include <chrono>
#include <cstdint>

namespace lonems::util {

inline constexpr int64_t kFileTimeAtUnixEpoch = 116444736000000000;
inline constexpr int64_t kFileTimeTicksPerMilli = 10000;

[[nodiscard]] inline int64_t NowUnixMillis() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}

[[nodiscard]] constexpr int64_t UnixMillisToFileTime(int64_t unix_millis) {
  return (unix_millis * kFileTimeTicksPerMilli) + kFileTimeAtUnixEpoch;
}

}  // namespace lonems::util

#endif  // LONEMS_UTIL_TIME_H_
