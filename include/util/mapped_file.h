#ifndef LONEMS_UTIL_MAPPED_FILE_H_
#define LONEMS_UTIL_MAPPED_FILE_H_

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <utility>

namespace lonems::util {

// Read-only memory map of a whole file: pages load on first touch and the OS
// may drop them again, so a large mapped file costs no private memory.
class MappedFile {
 public:
  [[nodiscard]] static std::optional<MappedFile> Open(
      const std::filesystem::path& path);

  MappedFile(const MappedFile&) = delete;
  MappedFile& operator=(const MappedFile&) = delete;
  MappedFile(MappedFile&& other) noexcept
      : data_(std::exchange(other.data_, nullptr)),
        size_(std::exchange(other.size_, 0)) {}
  MappedFile& operator=(MappedFile&& other) noexcept {
    if (this != &other) {
      Unmap();
      data_ = std::exchange(other.data_, nullptr);
      size_ = std::exchange(other.size_, 0);
    }
    return *this;
  }
  ~MappedFile() { Unmap(); }

  [[nodiscard]] std::span<const std::byte> bytes() const {
    return {static_cast<const std::byte*>(data_), size_};
  }

 private:
  MappedFile(const void* data, size_t size) : data_(data), size_(size) {}
  void Unmap();

  const void* data_ = nullptr;
  size_t size_ = 0;
};

}  // namespace lonems::util

#endif  // LONEMS_UTIL_MAPPED_FILE_H_
