#ifndef LONEMS_UTIL_FIXED_STRING_H_
#define LONEMS_UTIL_FIXED_STRING_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <tuple>

namespace lonems::util {

// MYSQL_BIND::length is an unsigned long on every platform
using FixedLength = decltype(0UL);

template <size_t N>
struct FixedString {
  std::array<char, N> buffer{};
  FixedLength size = 0;

  [[nodiscard]] std::string_view view() const {
    return {buffer.data(), std::min<size_t>(size, N)};
  }
  [[nodiscard]] bool empty() const { return size == 0; }

  void assign(std::string_view text) {
    const size_t length = std::min(text.size(), N);
    std::copy_n(text.begin(), length, buffer.begin());
    size = static_cast<FixedLength>(length);
  }

  friend bool operator==(const FixedString& a, const FixedString& b) {
    return a.view() == b.view();
  }
};

template <size_t N>
struct FixedBytes {
  std::array<uint8_t, N> buffer{};
  FixedLength size = 0;

  [[nodiscard]] std::span<const uint8_t> view() const {
    return {buffer.data(), std::min<size_t>(size, N)};
  }

  void assign(std::span<const uint8_t> bytes) {
    const size_t length = std::min(bytes.size(), N);
    std::copy_n(bytes.begin(), length, buffer.begin());
    size = static_cast<FixedLength>(length);
  }

  friend bool operator==(const FixedBytes& a, const FixedBytes& b) {
    return std::ranges::equal(a.view(), b.view());
  }
};

template <size_t N>
[[nodiscard]] FixedString<N> MakeFixedString(std::string_view text) {
  FixedString<N> fixed;
  fixed.assign(text);
  return fixed;
}

}  // namespace lonems::util

// Columns() over the members. Templates, so only callers build the tuple
#define LONEMS_COLUMNS(...)            \
  template <int = 0>                   \
  auto Columns() {                     \
    return std::tie(__VA_ARGS__);      \
  }                                    \
  template <int = 0>                   \
  [[nodiscard]] auto Columns() const { \
    return std::tie(__VA_ARGS__);      \
  }

#endif  // LONEMS_UTIL_FIXED_STRING_H_
