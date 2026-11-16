#ifndef LONEMS_UTIL_ASCII_H_
#define LONEMS_UTIL_ASCII_H_

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace lonems::util {

[[nodiscard]] constexpr char ToLowerAscii(const char c) {
  return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

[[nodiscard]] constexpr bool IsAlnumAscii(const char c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
         (c >= 'A' && c <= 'Z');
}

[[nodiscard]] constexpr bool EqualsIgnoreCase(const char left,
                                              const char right) {
  return ToLowerAscii(left) == ToLowerAscii(right);
}

[[nodiscard]] constexpr bool EqualsIgnoreCase(const std::string_view left,
                                              const std::string_view right) {
  return std::ranges::equal(left, right, [](const char a, const char b) {
    return EqualsIgnoreCase(a, b);
  });
}

// Printable ASCII (space to tilde) and at most max_length characters
[[nodiscard]] constexpr bool IsPrintableAscii(const std::string_view text,
                                              const size_t max_length) {
  return text.size() <= max_length &&
         std::ranges::all_of(text,
                             [](const char c) { return c >= ' ' && c <= '~'; });
}

[[nodiscard]] constexpr bool ContainsIgnoreCase(const std::string_view text,
                                                const std::string_view part) {
  return part.empty() ||
         !std::ranges::search(text, part, [](const char a, const char b) {
            return EqualsIgnoreCase(a, b);
          }).empty();
}

// Without leading and trailing spaces, tabs and line breaks
[[nodiscard]] constexpr std::string_view TrimAscii(std::string_view text) {
  constexpr std::string_view kSpaces = " \t\r\n";
  const size_t first = text.find_first_not_of(kSpaces);
  if (first == std::string_view::npos) {
    return {};
  }
  text.remove_prefix(first);
  return text.substr(0, text.find_last_not_of(kSpaces) + 1);
}

}  // namespace lonems::util

#endif  // LONEMS_UTIL_ASCII_H_
