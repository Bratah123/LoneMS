#ifndef LONEMS_UTIL_LOG_H_
#define LONEMS_UTIL_LOG_H_

#include <cstdint>
#include <filesystem>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace lonems::util {

// kDebug lines go to the log file only, never to the console.
enum class LogLevel : uint8_t { kDebug, kInfo, kWarn, kError };

void WriteLogLine(LogLevel level, std::string_view message);

[[nodiscard]] std::filesystem::path LogDirectoryFromEnvironment();

// Starts LoneMS.log fresh and keeps the last run as LoneMS.previous.log.
void OpenLogFile(const std::filesystem::path& directory);

void InstallCrashLogging();

std::string HexDump(std::span<const uint8_t> bytes);

template <typename... Args>
void LogDebug(std::format_string<Args...> format, Args&&... args) {
  WriteLogLine(LogLevel::kDebug,
               std::format(format, std::forward<Args>(args)...));
}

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
