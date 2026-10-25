#ifndef LONEMS_UTIL_LOG_H_
#define LONEMS_UTIL_LOG_H_

#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace lonems::util {

enum class LogLevel : uint8_t { kInfo, kWarn, kError };

void WriteLogLine(LogLevel level, std::string_view message);

std::string HexDump(std::span<const uint8_t> bytes);

template <typename... Args>
void LogInfo(std::format_string<Args...> format, Args&&... args) {
  WriteLogLine(LogLevel::kInfo,
               std::format(format, std::forward<Args>(args)...));
}

template <typename... Args>
void LogWarn(std::format_string<Args...> format, Args&&... args) {
  WriteLogLine(LogLevel::kWarn,
               std::format(format, std::forward<Args>(args)...));
}

template <typename... Args>
void LogError(std::format_string<Args...> format, Args&&... args) {
  WriteLogLine(LogLevel::kError,
               std::format(format, std::forward<Args>(args)...));
}

}  // namespace lonems::util

#endif  // LONEMS_UTIL_LOG_H_
