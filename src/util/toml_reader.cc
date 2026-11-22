#include "util/toml_reader.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <string_view>
#include <system_error>
#include <vector>

namespace lonems::util {

std::vector<std::filesystem::path> TomlFilesIn(
    const std::filesystem::path& directory) {
  std::vector<std::filesystem::path> files;
  std::error_code error;
  for (const auto& entry :
       std::filesystem::directory_iterator(directory, error)) {
    if (entry.is_regular_file() && entry.path().extension() == ".toml") {
      files.push_back(entry.path());
    }
  }
  std::ranges::sort(files);
  return files;
}

std::filesystem::path DataPathFromEnvironment(
    const char* const override_variable, const std::string_view relative) {
  if (const char* path = std::getenv(override_variable);
      path != nullptr && *path != '\0') {
    return path;
  }
  const char* data = std::getenv("LONEMS_DATA_DIR");
  const std::filesystem::path root =
      data != nullptr && *data != '\0' ? data : LONEMS_DATA_DIR;
  return root / relative;
}

}  // namespace lonems::util
