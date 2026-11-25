#ifndef LONEMS_UTIL_TIME_H_
#define LONEMS_UTIL_TIME_H_

#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <optional>
#include <string_view>
#include <system_error>

namespace lonems::util {

inline constexpr int64_t kFileTimeAtUnixEpoch = 116444736000000000;
inline constexpr int64_t kFileTimeTicksPerMilli = 10000;
inline constexpr int64_t kMillisPerDay = 86'400'000;
inline constexpr int64_t kMillisPerHour = 3'600'000;
inline constexpr int64_t kMillisPerMinute = 60'000;
inline constexpr int64_t kMillisPerSecond = 1000;
inline constexpr int32_t kMillisPerSecond32 = 1000;

[[nodiscard]] constexpr int64_t SteadyMillis(
    const std::chrono::steady_clock::time_point at) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             at.time_since_epoch())
      .count();
}

[[nodiscard]] constexpr int64_t UnixMillis(
    const std::chrono::system_clock::time_point at) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             at.time_since_epoch())
      .count();
}

[[nodiscard]] constexpr std::chrono::system_clock::time_point
SystemTimeFromUnixMillis(const int64_t unix_millis) {
  return std::chrono::system_clock::time_point(
      std::chrono::duration_cast<std::chrono::system_clock::duration>(
          std::chrono::milliseconds(unix_millis)));
}

[[nodiscard]] inline int64_t NowUnixMillis() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}

[[nodiscard]] inline int64_t NowSteadyMillis() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

[[nodiscard]] inline double MillisSince(
    const std::chrono::steady_clock::time_point start) {
  return std::chrono::duration<double, std::milli>(
             std::chrono::steady_clock::now() - start)
      .count();
}

[[nodiscard]] inline double MicrosSince(
    const std::chrono::steady_clock::time_point start) {
  return std::chrono::duration<double, std::micro>(
             std::chrono::steady_clock::now() - start)
      .count();
}

[[nodiscard]] constexpr int64_t UnixMillisToFileTime(int64_t unix_millis) {
  return (unix_millis * kFileTimeTicksPerMilli) + kFileTimeAtUnixEpoch;
}

[[nodiscard]] constexpr int64_t FileTimeToUnixMillis(int64_t file_time) {
  return (file_time - kFileTimeAtUnixEpoch) / kFileTimeTicksPerMilli;
}

// Unix millis 0 means unset. The client's unset date differs per field
[[nodiscard]] constexpr int64_t ToFileTime(const int64_t unix_millis,
                                           const int64_t unset_file_time = 0) {
  return unix_millis == 0 ? unset_file_time : UnixMillisToFileTime(unix_millis);
}

[[nodiscard]] constexpr int64_t FromFileTime(
    const int64_t file_time, const int64_t unset_file_time = 0) {
  return file_time == unset_file_time ? 0 : FileTimeToUnixMillis(file_time);
}

struct LocalWeekHour {
  // 0 is Sunday
  int32_t weekday = 0;
  int32_t hour = 0;
  // Unix millis of the next local hour
  int64_t next_hour = 0;
};

// The host's local weekday and hour, so a half hour time zone works too
[[nodiscard]] inline LocalWeekHour ToLocalWeekHour(const int64_t unix_millis) {
  constexpr int64_t kSecondsPerMinute = 60;
  constexpr int64_t kMinutesPerHour = 60;
  const auto seconds = static_cast<std::time_t>(unix_millis / kMillisPerSecond);
  std::tm local{};
#ifdef _WIN32
  localtime_s(&local, &seconds);
#else
  localtime_r(&seconds, &local);
#endif
  const int64_t into_hour =
      ((local.tm_min * kSecondsPerMinute) + local.tm_sec) * kMillisPerSecond +
      unix_millis % kMillisPerSecond;
  return {
      .weekday = local.tm_wday,
      .hour = local.tm_hour,
      .next_hour = unix_millis - into_hour +
                   (kMinutesPerHour * kSecondsPerMinute * kMillisPerSecond)};
}

// A YYYYMMDDHH text of exactly 10 digits as Unix millis, read as UTC
[[nodiscard]] inline std::optional<int64_t> ParseDateHour(
    const std::string_view text) {
  constexpr size_t kDateHourDigits = 10;
  constexpr int64_t kFieldScale = 100;
  constexpr int64_t kHoursPerDay = 24;
  int64_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (text.size() != kDateHourDigits || error != std::errc() ||
      end != text.data() + text.size()) {
    return std::nullopt;
  }
  const int64_t hour = value % kFieldScale;
  value /= kFieldScale;
  const int64_t day = value % kFieldScale;
  value /= kFieldScale;
  const int64_t month = value % kFieldScale;
  const int64_t year = value / kFieldScale;
  const std::chrono::year_month_day date{
      std::chrono::year(static_cast<int32_t>(year)),
      std::chrono::month(static_cast<uint32_t>(month)),
      std::chrono::day(static_cast<uint32_t>(day))};
  if (!date.ok() || hour >= kHoursPerDay) {
    return std::nullopt;
  }
  const std::chrono::sys_time<std::chrono::hours> at =
      std::chrono::sys_days(date) + std::chrono::hours(hour);
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             at.time_since_epoch())
      .count();
}

// US Pacific civil date as YYYYMMDD, with the 2007 US daylight saving rule
[[nodiscard]] inline uint32_t PacificCivilDate(const int64_t unix_millis) {
  using std::chrono::days;
  using std::chrono::hours;
  using std::chrono::milliseconds;
  using std::chrono::sys_days;
  constexpr hours kStandardOffset{8};
  constexpr hours kChangeHour{2};
  constexpr hours kOneHour{1};
  constexpr unsigned kMarch = 3;
  constexpr unsigned kNovember = 11;
  constexpr unsigned kSecondSunday = 2;
  constexpr unsigned kFirstSunday = 1;
  constexpr int kYearScale = 10000;
  constexpr int kMonthScale = 100;
  const std::chrono::sys_time<milliseconds> utc{milliseconds{unix_millis}};
  const auto standard = utc - kStandardOffset;
  const std::chrono::year year =
      std::chrono::year_month_day{std::chrono::floor<days>(standard)}.year();
  const sys_days dst_start{year / std::chrono::month{kMarch} /
                           std::chrono::Sunday[kSecondSunday]};
  const sys_days dst_end{year / std::chrono::month{kNovember} /
                         std::chrono::Sunday[kFirstSunday]};
  const bool daylight = standard >= dst_start + kChangeHour &&
                        standard < dst_end + kChangeHour - kOneHour;
  const auto local = daylight ? standard + kOneHour : standard;
  const std::chrono::year_month_day date{std::chrono::floor<days>(local)};
  return static_cast<uint32_t>(
      static_cast<int>(date.year()) * kYearScale +
      static_cast<int>(static_cast<unsigned>(date.month())) * kMonthScale +
      static_cast<int>(static_cast<unsigned>(date.day())));
}

}  // namespace lonems::util

#endif  // LONEMS_UTIL_TIME_H_
