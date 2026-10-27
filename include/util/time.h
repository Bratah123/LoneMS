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

[[nodiscard]] constexpr int64_t FileTimeToUnixMillis(int64_t file_time) {
  return (file_time - kFileTimeAtUnixEpoch) / kFileTimeTicksPerMilli;
}

// Unix millis 0 means unset. The client's unset date differs per field.
[[nodiscard]] constexpr int64_t ToFileTime(int64_t unix_millis,
                                           int64_t unset_file_time = 0) {
  return unix_millis == 0 ? unset_file_time : UnixMillisToFileTime(unix_millis);
}

[[nodiscard]] constexpr int64_t FromFileTime(int64_t file_time,
                                             int64_t unset_file_time = 0) {
  return file_time == unset_file_time ? 0 : FileTimeToUnixMillis(file_time);
}

}  // namespace lonems::util

#endif  // LONEMS_UTIL_TIME_H_
