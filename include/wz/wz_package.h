#ifndef LONEMS_WZ_WZ_PACKAGE_H_
#define LONEMS_WZ_WZ_PACKAGE_H_

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "util/mapped_file.h"
#include "util/numeric.h"

namespace lonems::wz {

[[nodiscard]] inline std::optional<int32_t> ParseImageId(
    std::string_view name) {
  if (!name.ends_with(".img")) {
    return std::nullopt;
  }
  name.remove_suffix(4);
  return util::ParseInt32(name);
}

enum class WzNodeType : uint8_t {
  kDirectory,
  kInt,
  kDouble,
  kString,
  kVector,
  kUol,
  kCanvas,
  kSound,
  kNull,
  kExtended,
};

struct WzVector {
  int32_t x = 0;
  int32_t y = 0;
};

struct WzRawNode {
  uint32_t name;
  uint32_t parent;
  uint32_t first_child;
  uint32_t child_count_and_type;
  int64_t value;
};

class WzPackage;

class WzProperty {
 public:
  WzProperty() = default;
  WzProperty(const WzPackage* package, uint32_t index)
      : package_(package), index_(index) {}

  [[nodiscard]] bool valid() const { return package_ != nullptr; }
  explicit operator bool() const { return valid(); }

  [[nodiscard]] std::string_view name() const;
  [[nodiscard]] WzNodeType type() const;
  [[nodiscard]] uint32_t child_count() const;
  [[nodiscard]] WzProperty child(uint32_t position) const;
  [[nodiscard]] WzProperty parent() const;

  [[nodiscard]] WzProperty operator[](std::string_view child_name) const;
  // Slash-separated path relative to this node. ".." moves to the parent
  [[nodiscard]] WzProperty Resolve(std::string_view path) const;
  [[nodiscard]] WzProperty ResolveUol() const;

  [[nodiscard]] int32_t GetInt(int32_t fallback = 0) const;
  [[nodiscard]] int64_t GetLong(int64_t fallback = 0) const;
  [[nodiscard]] double GetDouble(double fallback = 0) const;
  [[nodiscard]] std::string_view GetString(
      std::string_view fallback = {}) const;
  [[nodiscard]] WzVector GetVector() const;

  [[nodiscard]] int32_t GetInt(std::string_view child_name,
                               int32_t fallback) const {
    return (*this)[child_name].GetInt(fallback);
  }

  // A list node such as req: one child's int is the value
  [[nodiscard]] bool ListsInt(int32_t value) const;
  // ListsInt, or a list with no children, which allows any value
  [[nodiscard]] bool ListsIntOrEmpty(int32_t value) const;

  class Iterator {
   public:
    Iterator(const WzPackage* package, uint32_t index)
        : package_(package), index_(index) {}
    WzProperty operator*() const { return {package_, index_}; }
    Iterator& operator++() {
      ++index_;
      return *this;
    }
    bool operator==(const Iterator& other) const {
      return index_ == other.index_;
    }

   private:
    const WzPackage* package_;
    uint32_t index_;
  };

  [[nodiscard]] Iterator begin() const;
  [[nodiscard]] Iterator end() const;

 private:
  [[nodiscard]] const WzRawNode& raw() const;

  const WzPackage* package_ = nullptr;
  uint32_t index_ = 0;
};

enum class WzCacheResult : uint8_t { kLoaded, kBaked };

class WzPackage {
 public:
  // Loads cache_dir/<name>.bin, re-baking it from source_dir/<name>/*.xml
  // when it is missing, corrupt, or older than the XML. Throws on failure
  static WzPackage Open(const std::filesystem::path& source_dir,
                        const std::filesystem::path& cache_dir,
                        std::string_view name);

  WzPackage(const WzPackage&) = delete;
  WzPackage& operator=(const WzPackage&) = delete;
  WzPackage(WzPackage&&) noexcept = default;
  WzPackage& operator=(WzPackage&&) noexcept = default;
  ~WzPackage() = default;

  [[nodiscard]] WzProperty root() const { return {this, 0}; }
  [[nodiscard]] const std::string& name() const { return name_; }
  [[nodiscard]] uint32_t node_count() const { return node_count_; }
  [[nodiscard]] size_t byte_size() const { return byte_size_; }
  [[nodiscard]] WzCacheResult cache_result() const { return cache_result_; }

  [[nodiscard]] const WzRawNode& node(uint32_t index) const {
    return nodes_[index];
  }
  [[nodiscard]] std::string_view string(uint32_t offset) const;

 private:
  WzPackage() = default;

  std::string name_;
  std::optional<util::MappedFile> mapping_;
  size_t byte_size_ = 0;
  const WzRawNode* nodes_ = nullptr;
  uint32_t node_count_ = 0;
  const char* strings_ = nullptr;
  uint32_t string_bytes_ = 0;
  WzCacheResult cache_result_ = WzCacheResult::kLoaded;

  friend class WzPackageLoader;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_WZ_PACKAGE_H_
