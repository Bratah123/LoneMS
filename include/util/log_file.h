#ifndef LONEMS_UTIL_LOG_FILE_H_
#define LONEMS_UTIL_LOG_FILE_H_

#include <filesystem>

namespace lonems::util {

[[nodiscard]] std::filesystem::path LogDirectoryFromEnvironment();

// Starts LoneMS.log fresh and keeps the last run as LoneMS.previous.log
void OpenLogFile(const std::filesystem::path& directory);

}  // namespace lonems::util

#endif  // LONEMS_UTIL_LOG_FILE_H_
