#ifndef LONEMS_UTIL_NUMERIC_H_
#define LONEMS_UTIL_NUMERIC_H_

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <system_error>

namespace lonems::util {

inline constexpr double kBytesPerMiB = 1024.0 * 1024.0;

inline constexpr int64_t kPercent = 100;
inline constexpr int32_t kPercent32 = 100;
// dbl_1AC7C30, the 100.0 the client's damage formulas divide rates by
inline constexpr double kPercentDouble = 100.0;

// INT32_MIN / INT32_MAX, since windows.h defines min and max as macros
[[nodiscard]] constexpr int32_t ClampToInt32(const int64_t value) {
  return static_cast<int32_t>(std::clamp<int64_t>(value, INT32_MIN, INT32_MAX));
}

[[nodiscard]] constexpr int16_t ClampToInt16(const int32_t value) {
  return static_cast<int16_t>(std::clamp<int32_t>(value, INT16_MIN, INT16_MAX));
}

[[nodiscard]] constexpr uint8_t ClampToUint8(const int32_t value) {
  return static_cast<uint8_t>(std::clamp<int32_t>(value, 0, UINT8_MAX));
}

// The client's __ftol2_sse: truncation, INT32_MIN for NaN or out of range
[[nodiscard]] constexpr int32_t TruncateToInt32(const double value) {
  if (value > -2147483649.0 && value < 2147483648.0) {
    return static_cast<int32_t>(value);
  }
  return INT32_MIN;
}

// The client's imul / add on int32, which wrap instead of overflowing
[[nodiscard]] constexpr int32_t MulWrapped(const int32_t a, const int32_t b) {
  return static_cast<int32_t>(static_cast<uint32_t>(a) *
                              static_cast<uint32_t>(b));
}
[[nodiscard]] constexpr int32_t AddWrapped(const int32_t a, const int32_t b) {
  return static_cast<int32_t>(static_cast<uint32_t>(a) +
                              static_cast<uint32_t>(b));
}
[[nodiscard]] constexpr int32_t SubWrapped(const int32_t a, const int32_t b) {
  return static_cast<int32_t>(static_cast<uint32_t>(a) -
                              static_cast<uint32_t>(b));
}

[[nodiscard]] constexpr double BytesToMiB(const uint64_t bytes) {
  return static_cast<double>(bytes) / kBytesPerMiB;
}

// The whole text as a decimal int32 ("001" is 1), nullopt for anything else
[[nodiscard]] inline std::optional<int32_t> ParseInt32(
    const std::string_view text) {
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

[[nodiscard]] inline std::optional<int64_t> ParseInt64(
    const std::string_view text) {
  int64_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

// Unlike ParseLeadingInt32: no spaces or '+', and 0 on overflow, not a clamp
[[nodiscard]] inline int32_t ParseInt32Prefix(const std::string_view text) {
  int32_t value = 0;
  std::from_chars(text.data(), text.data() + text.size(), value);
  return value;
}

// The client's atoi: spaces, a sign, then digits up to the first other char.
// 0 without digits, clamped to int32
[[nodiscard]] constexpr int32_t ParseLeadingInt32(const std::string_view text) {
  size_t index = 0;
  while (index < text.size() &&
         (text[index] == ' ' || (text[index] >= '\t' && text[index] <= '\r'))) {
    ++index;
  }
  bool negative = false;
  if (index < text.size() && (text[index] == '+' || text[index] == '-')) {
    negative = text[index] == '-';
    ++index;
  }
  constexpr int64_t kLimit = int64_t{INT32_MAX} + 1;
  int64_t value = 0;
  for (; index < text.size() && text[index] >= '0' && text[index] <= '9';
       ++index) {
    value = std::min(value * 10 + (text[index] - '0'), kLimit);
  }
  return ClampToInt32(negative ? -value : value);
}

}  // namespace lonems::util

#endif  // LONEMS_UTIL_NUMERIC_H_
