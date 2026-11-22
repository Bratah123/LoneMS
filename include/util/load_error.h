#ifndef LONEMS_UTIL_LOAD_ERROR_H_
#define LONEMS_UTIL_LOAD_ERROR_H_

#include <cstdint>
#include <format>
#include <string>

namespace lonems::util {

// A problem in a data file, printed as path:line: key: message
struct LoadError {
  std::string path;
  int32_t line = 0;
  std::string key;
  std::string message;

  [[nodiscard]] std::string ToString() const {
    return std::format("{}:{}: {}: {}", path, line, key, message);
  }
};

}  // namespace lonems::util

#endif  // LONEMS_UTIL_LOAD_ERROR_H_
