#include "util/mapped_file.h"

#include <cstddef>
#include <filesystem>
#include <optional>

#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace lonems::util {

std::optional<MappedFile> MappedFile::Open(const std::filesystem::path& path) {
#ifdef _WIN32
  HANDLE file =
      CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                  OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) {
    return std::nullopt;
  }
  LARGE_INTEGER size{};
  HANDLE mapping = nullptr;
  if (GetFileSizeEx(file, &size) != 0 && size.QuadPart > 0) {
    mapping = CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
  }
  CloseHandle(file);
  if (mapping == nullptr) {
    return std::nullopt;
  }
  const void* view = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
  CloseHandle(mapping);
  if (view == nullptr) {
    return std::nullopt;
  }
  return MappedFile(view, static_cast<size_t>(size.QuadPart));
#else
  const int file = open(path.c_str(), O_RDONLY | O_CLOEXEC);
  if (file < 0) {
    return std::nullopt;
  }
  struct stat status{};
  void* view = MAP_FAILED;
  if (fstat(file, &status) == 0 && status.st_size > 0) {
    view = mmap(nullptr, static_cast<size_t>(status.st_size), PROT_READ,
                MAP_PRIVATE, file, 0);
  }
  close(file);
  if (view == MAP_FAILED) {
    return std::nullopt;
  }
  return MappedFile(view, static_cast<size_t>(status.st_size));
#endif
}

void MappedFile::Unmap() {
  if (data_ == nullptr) {
    return;
  }
#ifdef _WIN32
  UnmapViewOfFile(data_);
#else
  munmap(const_cast<void*>(data_), size_);
#endif
  data_ = nullptr;
  size_ = 0;
}

}  // namespace lonems::util
