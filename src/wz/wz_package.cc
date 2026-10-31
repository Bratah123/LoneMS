#include "wz/wz_package.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "util/mapped_file.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace lonems::wz {

namespace fs = std::filesystem;

namespace {

static_assert(std::endian::native == std::endian::little,
              "the WZ cache format is little-endian");
static_assert(sizeof(WzRawNode) == 24);

constexpr uint64_t kMagic = 0x5A57534D454E4F4CULL;
constexpr uint32_t kFormatVersion = 3;
constexpr uint32_t kNoNode = 0xFFFFFFFF;
constexpr uint32_t kChildCountMask = 0x00FFFFFF;
constexpr uint32_t kTypeShift = 24;

struct CacheHeader {
  uint64_t magic;
  uint32_t format_version;
  uint32_t node_count;
  uint64_t fingerprint;
  uint32_t string_bytes;
  uint32_t reserved;
};

static_assert(sizeof(CacheHeader) == 32);

constexpr uint32_t PackChildCountAndType(const uint32_t count,
                                         const WzNodeType type) {
  return (count & kChildCountMask) |
         (uint32_t{std::to_underlying(type)} << kTypeShift);
}

constexpr int64_t PackVector(const int32_t x, const int32_t y) {
  return static_cast<int64_t>(
      (static_cast<uint64_t>(static_cast<uint32_t>(y)) << 32) |
      static_cast<uint32_t>(x));
}

class Fnv1a {
 public:
  void Add(const std::string_view bytes) {
    for (const char byte : bytes) {
      hash_ = (hash_ ^ static_cast<uint8_t>(byte)) * 0x100000001B3ULL;
    }
  }
  void Add(const uint64_t value) {
    std::array<char, sizeof(value)> bytes{};
    std::memcpy(bytes.data(), &value, sizeof(value));
    Add(std::string_view(bytes.data(), bytes.size()));
  }
  [[nodiscard]] uint64_t value() const { return hash_; }

 private:
  uint64_t hash_ = 0xCBF29CE484222325ULL;
};

struct SourceEntry {
  uint32_t offset = 0;
  uint32_t length = 0;
  uint64_t size = 0;
  uint64_t write_time = 0;
};

struct SourceListing {
  std::string paths;
  std::vector<SourceEntry> files;

  [[nodiscard]] std::string_view Relative(const SourceEntry& file) const {
    return {paths.data() + file.offset, file.length};
  }
};

std::string Utf8(const fs::path& path) {
  const std::u8string text = path.generic_u8string();
  return {reinterpret_cast<const char*>(text.data()), text.size()};
}

void AppendSourceEntry(SourceListing& out, const std::string_view prefix,
                       const std::string_view name, const uint64_t size,
                       const uint64_t write_time) {
  const size_t entry_len = prefix.size() + name.size();
  if (entry_len > std::numeric_limits<uint32_t>::max() ||
      out.paths.size() > std::numeric_limits<uint32_t>::max() - entry_len) {
    throw std::runtime_error("WZ source listing exceeded 4 GiB of path text");
  }
  const auto offset = static_cast<uint32_t>(out.paths.size());
  out.paths.append(prefix);
  out.paths.append(name);
  out.files.push_back({.offset = offset,
                       .length = static_cast<uint32_t>(entry_len),
                       .size = size,
                       .write_time = write_time});
}

#ifdef _WIN32
// One FindFirstFileExW pass: per-file stat took seconds on Character.wz
void Walk(const fs::path& directory, const std::string& prefix,
          SourceListing& out) {
  WIN32_FIND_DATAW data{};
  HANDLE find = FindFirstFileExW((directory / L"*").c_str(), FindExInfoBasic,
                                 &data, FindExSearchNameMatch, nullptr,
                                 FIND_FIRST_EX_LARGE_FETCH);
  if (find == INVALID_HANDLE_VALUE) {
    throw std::runtime_error(std::format("cannot list {}", Utf8(directory)));
  }
  do {
    const std::wstring_view name(static_cast<const wchar_t*>(data.cFileName));
    if (name == L"." || name == L"..") {
      continue;
    }
    const std::string utf8_name = Utf8(fs::path(name));
    if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
      Walk(directory / name, prefix + utf8_name + "/", out);
    } else if (name.ends_with(L".xml")) {
      AppendSourceEntry(
          out, prefix, utf8_name,
          (uint64_t{data.nFileSizeHigh} << 32) | data.nFileSizeLow,
          (uint64_t{data.ftLastWriteTime.dwHighDateTime} << 32) |
              data.ftLastWriteTime.dwLowDateTime);
    }
  } while (FindNextFileW(find, &data) != 0);
  FindClose(find);
}
#else
class DirCloser {
 public:
  explicit DirCloser(DIR* dir) : dir_(dir) {}
  DirCloser(const DirCloser&) = delete;
  DirCloser& operator=(const DirCloser&) = delete;
  DirCloser(DirCloser&&) = delete;
  DirCloser& operator=(DirCloser&&) = delete;
  ~DirCloser() {
    if (dir_ != nullptr) {
      closedir(dir_);
    }
  }

 private:
  DIR* dir_ = nullptr;
};

class FdCloser {
 public:
  explicit FdCloser(const int fd) : fd_(fd) {}
  FdCloser(const FdCloser&) = delete;
  FdCloser& operator=(const FdCloser&) = delete;
  FdCloser(FdCloser&&) = delete;
  FdCloser& operator=(FdCloser&&) = delete;
  ~FdCloser() {
    if (fd_ >= 0) {
      close(fd_);
    }
  }

 private:
  int fd_ = -1;
};

uint64_t StatWriteTime(const struct stat& status, const uint64_t epoch_offset) {
#ifdef __APPLE__
  const auto sec = status.st_mtimespec.tv_sec;
  const auto nsec = status.st_mtimespec.tv_nsec;
#else
  const auto sec = status.st_mtim.tv_sec;
  const auto nsec = status.st_mtim.tv_nsec;
#endif
  using FileDuration = fs::file_time_type::duration;
  if constexpr (std::is_same_v<FileDuration, std::chrono::nanoseconds>) {
    return static_cast<uint64_t>(sec) * 1'000'000'000ULL +
           static_cast<uint64_t>(nsec) + epoch_offset;
  } else {
    const auto sys_time =
        std::chrono::sys_seconds{std::chrono::seconds{sec}} +
        std::chrono::nanoseconds{nsec};
    return static_cast<uint64_t>(
        std::chrono::duration_cast<FileDuration>(
            std::chrono::clock_cast<std::chrono::file_clock>(sys_time)
                .time_since_epoch())
            .count());
  }
}

void RecordXmlIfRegular(const int fd, const char* entry_name,
                        const std::string_view name, const unsigned char dtype,
                        const bool statted, struct stat& status,
                        const std::string_view prefix, SourceListing& out,
                        const uint64_t epoch_offset) {
  if (!name.ends_with(".xml")) {
    return;
  }
  if (!statted || dtype == DT_LNK) {
    const int flags = dtype == DT_LNK ? 0 : AT_SYMLINK_NOFOLLOW;
    if (fstatat(fd, entry_name, &status, flags) != 0) {
      if (dtype == DT_LNK) {
        return;
      }
      throw std::runtime_error(
          std::format("cannot stat {}{}", prefix, name));
    }
    if (!S_ISREG(status.st_mode)) {
      return;
    }
  }
  AppendSourceEntry(out, prefix, name, static_cast<uint64_t>(status.st_size),
                    StatWriteTime(status, epoch_offset));
}

int OpenDirAt(const int base_fd, const char* path) noexcept {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
  return openat(base_fd, path, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
}

void WalkPosix(const int fd, std::string& prefix, SourceListing& out,
               const uint64_t epoch_offset,
               std::vector<std::string>* deferred_subdirs = nullptr) {
  DIR* raw_dir = fdopendir(fd);
  if (raw_dir == nullptr) {
    close(fd);
    throw std::runtime_error(std::format("cannot list {}", prefix));
  }
  const DirCloser closer{raw_dir};
  while (true) {
    errno = 0;
    const dirent* entry = readdir(raw_dir);
    if (entry == nullptr) {
      if (errno != 0) {
        throw std::runtime_error(std::format("cannot read {}", prefix));
      }
      break;
    }
    const char* const entry_name = std::data(entry->d_name);
    const std::string_view name(entry_name);
    if (name == "." || name == "..") {
      continue;
    }
    unsigned char dtype = entry->d_type;
    struct stat status{};
    bool statted = false;
    if (dtype == DT_UNKNOWN) {
      if (fstatat(fd, entry_name, &status, AT_SYMLINK_NOFOLLOW) != 0) {
        throw std::runtime_error(
            std::format("cannot stat {}{}", prefix, name));
      }
      statted = true;
      if (S_ISDIR(status.st_mode)) {
        dtype = DT_DIR;
      } else if (S_ISREG(status.st_mode)) {
        dtype = DT_REG;
      } else if (S_ISLNK(status.st_mode)) {
        dtype = DT_LNK;
      }
    }
    if (dtype == DT_DIR) {
      if (deferred_subdirs != nullptr) {
        deferred_subdirs->emplace_back(prefix).append(name);
        continue;
      }
      const int sub_fd = OpenDirAt(fd, entry_name);
      if (sub_fd < 0) {
        throw std::runtime_error(
            std::format("cannot open {}{}", prefix, name));
      }
      const size_t saved = prefix.size();
      prefix.append(name);
      prefix.push_back('/');
      WalkPosix(sub_fd, prefix, out, epoch_offset);
      prefix.resize(saved);
    } else if (dtype == DT_REG || dtype == DT_LNK) {
      RecordXmlIfRegular(fd, entry_name, name, dtype, statted, status, prefix,
                         out, epoch_offset);
    }
  }
}
#endif

SourceListing ListSourceFiles(const fs::path& source_dir) {
  SourceListing out;
#ifdef _WIN32
  Walk(source_dir, "", out);
#else
  static const auto kEpochOffset = static_cast<uint64_t>(
      std::chrono::duration_cast<fs::file_time_type::duration>(
          std::chrono::clock_cast<std::chrono::file_clock>(
              std::chrono::sys_seconds{})
              .time_since_epoch())
          .count());
  const int root_fd = OpenDirAt(AT_FDCWD, source_dir.c_str());
  if (root_fd < 0) {
    throw std::runtime_error(std::format("cannot list {}", Utf8(source_dir)));
  }
  out.paths.reserve(4096);
  out.files.reserve(128);
  std::string prefix;
  prefix.reserve(256);
  std::vector<std::string> subdirs;
  WalkPosix(root_fd, prefix, out, kEpochOffset, &subdirs);

  if (!subdirs.empty()) {
    const int base_fd = OpenDirAt(AT_FDCWD, source_dir.c_str());
    if (base_fd < 0) {
      throw std::runtime_error(
          std::format("cannot reopen {}", Utf8(source_dir)));
    }
    const FdCloser guard{base_fd};

    // Expand nested directory layers (e.g. Map.wz/Map/Map0..Map9) while keeping
    // packages with many top-level folders (e.g. Character.wz) directly sharded
    std::vector<std::string> work;
    if (subdirs.size() <= 16) {
      work.reserve(subdirs.size() * 2);
      for (const std::string& sub : subdirs) {
        const int sub_fd = OpenDirAt(base_fd, sub.c_str());
        if (sub_fd < 0) {
          throw std::runtime_error(
              std::format("cannot open {}/{}", Utf8(source_dir), sub));
        }
        prefix = sub;
        prefix.push_back('/');
        WalkPosix(sub_fd, prefix, out, kEpochOffset, &work);
      }
    } else {
      work = std::move(subdirs);
    }

    if (work.size() < 8) {
      for (const std::string& dir : work) {
        const int dir_fd = OpenDirAt(base_fd, dir.c_str());
        if (dir_fd < 0) {
          throw std::runtime_error(
              std::format("cannot open {}/{}", Utf8(source_dir), dir));
        }
        prefix = dir;
        prefix.push_back('/');
        WalkPosix(dir_fd, prefix, out, kEpochOffset);
      }
    } else {
      const size_t worker_count = std::min<size_t>(work.size(), 8);
      std::vector<SourceListing> locals(worker_count);
      std::vector<std::exception_ptr> errors(worker_count);
      std::atomic<size_t> next{0};
      {
        std::vector<std::jthread> pool;
        pool.reserve(worker_count - 1);
        const auto run_worker = [&](const size_t slot) {
          try {
            std::string local_prefix;
            local_prefix.reserve(256);
            while (true) {
              const size_t idx = next.fetch_add(1, std::memory_order_relaxed);
              if (idx >= work.size()) {
                break;
              }
              const int dir_fd = OpenDirAt(base_fd, work[idx].c_str());
              if (dir_fd < 0) {
                throw std::runtime_error(std::format(
                    "cannot open {}/{}", Utf8(source_dir), work[idx]));
              }
              local_prefix = work[idx];
              local_prefix.push_back('/');
              WalkPosix(dir_fd, local_prefix, locals[slot], kEpochOffset);
            }
          } catch (...) {
            errors[slot] = std::current_exception();
          }
        };
        for (size_t slot = 1; slot < worker_count; ++slot) {
          pool.emplace_back(run_worker, slot);
        }
        run_worker(0);
      }
      for (const std::exception_ptr& error : errors) {
        if (error) {
          std::rethrow_exception(error);
        }
      }
      size_t added_path_bytes = 0;
      size_t added_files = 0;
      for (const SourceListing& local : locals) {
        added_path_bytes += local.paths.size();
        added_files += local.files.size();
      }
      if (out.paths.size() + added_path_bytes >
          std::numeric_limits<uint32_t>::max()) {
        throw std::runtime_error(
            "WZ source listing exceeded 4 GiB of path text");
      }
      out.paths.reserve(out.paths.size() + added_path_bytes);
      out.files.reserve(out.files.size() + added_files);
      for (const SourceListing& local : locals) {
        const auto base_offset = static_cast<uint32_t>(out.paths.size());
        out.paths.append(local.paths);
        for (SourceEntry entry : local.files) {
          entry.offset += base_offset;
          out.files.push_back(entry);
        }
      }
    }
  }
#endif
  std::ranges::sort(out.files, [&](const SourceEntry& a, const SourceEntry& b) {
    return out.Relative(a) < out.Relative(b);
  });
  return out;
}

uint64_t Fingerprint(const SourceListing& listing) {
  Fnv1a hash;
  hash.Add(uint64_t{kFormatVersion});
  for (const SourceEntry& file : listing.files) {
    hash.Add(listing.Relative(file));
    hash.Add(file.size);
    hash.Add(file.write_time);
  }
  return hash.value();
}

std::string ReadFile(const fs::path& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    throw std::runtime_error(std::format("cannot open {}", path.string()));
  }
  std::string contents(fs::file_size(path), '\0');
  file.read(contents.data(), static_cast<std::streamsize>(contents.size()));
  return contents;
}

void AppendUtf8(std::string& out, const uint32_t code_point) {
  if (code_point < 0x80) {
    out += static_cast<char>(code_point);
  } else if (code_point < 0x800) {
    out += static_cast<char>(0xC0 | (code_point >> 6));
    out += static_cast<char>(0x80 | (code_point & 0x3F));
  } else if (code_point < 0x10000) {
    out += static_cast<char>(0xE0 | (code_point >> 12));
    out += static_cast<char>(0x80 | ((code_point >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (code_point & 0x3F));
  } else {
    out += static_cast<char>(0xF0 | (code_point >> 18));
    out += static_cast<char>(0x80 | ((code_point >> 12) & 0x3F));
    out += static_cast<char>(0x80 | ((code_point >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (code_point & 0x3F));
  }
}

// The dump writes one raw '&' (Map.wz/Obj/Tdungeon3.img "B&G"), so an '&'
// that does not start a known entity is kept as a literal character
bool DecodeEntities(const std::string_view raw, std::string& out) {
  out.clear();
  for (size_t i = 0; i < raw.size(); ++i) {
    if (raw[i] != '&') {
      out += raw[i];
      continue;
    }
    const size_t end = raw.find(';', i);
    const std::string_view entity = end == std::string_view::npos
                                        ? std::string_view()
                                        : raw.substr(i + 1, end - i - 1);
    if (entity == "amp") {
      out += '&';
    } else if (entity == "lt") {
      out += '<';
    } else if (entity == "gt") {
      out += '>';
    } else if (entity == "quot") {
      out += '"';
    } else if (entity == "apos") {
      out += '\'';
    } else if (entity.size() > 1 && entity.starts_with('#')) {
      const bool hex = entity[1] == 'x' || entity[1] == 'X';
      const std::string_view digits = entity.substr(hex ? 2 : 1);
      uint32_t code_point = 0;
      const auto [ptr, error] =
          std::from_chars(digits.data(), digits.data() + digits.size(),
                          code_point, hex ? 16 : 10);
      if (error != std::errc{} || ptr != digits.data() + digits.size() ||
          code_point > 0x10FFFF) {
        return false;
      }
      AppendUtf8(out, code_point);
    } else {
      out += '&';
      continue;
    }
    i = end;
  }
  return true;
}

struct Attributes {
  std::string name;
  std::string value;
  std::string_view x;
  std::string_view y;
  std::string_view width;
  std::string_view height;
  bool has_value = false;
};

template <typename T>
bool ParseNumber(const std::string_view text, T& out) {
  const auto [ptr, error] =
      std::from_chars(text.data(), text.data() + text.size(), out);
  return error == std::errc{} && ptr == text.data() + text.size();
}

class Baker {
 public:
  explicit Baker(const std::string_view package_name) {
    strings_.append(4, '\0');
    nodes_.push_back(
        {.name = Intern(package_name), .type = WzNodeType::kDirectory});
    directories_.emplace("", 0);
  }

  void AddFile(const fs::path& source_dir, const std::string_view relative) {
    const fs::path path =
        source_dir / std::u8string_view(
                         reinterpret_cast<const char8_t*>(relative.data()),
                         relative.size());
    const std::string contents = ReadFile(path);
    const size_t slash = relative.rfind('/');
    const uint32_t directory =
        Directory(slash == std::string_view::npos
                      ? std::string()
                      : std::string(relative.substr(0, slash)));
    Parse(contents, directory, path);
  }

  [[nodiscard]] std::vector<uint64_t> Serialize(
      const uint64_t fingerprint) const {
    std::vector<uint32_t> order;
    order.reserve(nodes_.size());
    std::vector<WzRawNode> raw(nodes_.size());
    order.push_back(0);
    raw[0].parent = kNoNode;
    for (size_t position = 0; position < order.size(); ++position) {
      const TempNode& node = nodes_[order[position]];
      WzRawNode& out = raw[position];
      out.name = node.name;
      out.value = node.value;
      out.first_child = static_cast<uint32_t>(order.size());
      out.child_count_and_type =
          PackChildCountAndType(node.child_count, node.type);
      for (uint32_t child = node.first_child; child != kNoNode;
           child = nodes_[child].next_sibling) {
        raw[order.size()].parent = static_cast<uint32_t>(position);
        order.push_back(child);
      }
    }
    const CacheHeader header{
        .magic = kMagic,
        .format_version = kFormatVersion,
        .node_count = static_cast<uint32_t>(raw.size()),
        .fingerprint = fingerprint,
        .string_bytes = static_cast<uint32_t>(strings_.size()),
        .reserved = 0};
    const size_t bytes =
        sizeof(header) + raw.size() * sizeof(WzRawNode) + strings_.size();
    std::vector<uint64_t> storage((bytes + 7) / 8);
    auto* out = reinterpret_cast<char*>(storage.data());
    std::memcpy(out, &header, sizeof(header));
    std::memcpy(out + sizeof(header), raw.data(),
                raw.size() * sizeof(WzRawNode));
    std::memcpy(out + sizeof(header) + raw.size() * sizeof(WzRawNode),
                strings_.data(), strings_.size());
    return storage;
  }

  [[nodiscard]] static size_t SerializedSize(
      const std::vector<uint64_t>& storage) {
    CacheHeader header{};
    std::memcpy(&header, storage.data(), sizeof(header));
    return sizeof(header) + size_t{header.node_count} * sizeof(WzRawNode) +
           header.string_bytes;
  }

 private:
  struct TempNode {
    uint32_t name = 0;
    WzNodeType type = WzNodeType::kNull;
    int64_t value = 0;
    uint32_t first_child = kNoNode;
    uint32_t last_child = kNoNode;
    uint32_t next_sibling = kNoNode;
    uint32_t child_count = 0;
  };

  uint32_t Intern(const std::string_view text) {
    if (const auto found = interned_.find(std::string(text));
        found != interned_.end()) {
      return found->second;
    }
    const auto offset = static_cast<uint32_t>(strings_.size());
    const auto length = static_cast<uint32_t>(text.size());
    strings_.append(reinterpret_cast<const char*>(&length), sizeof(length));
    strings_.append(text);
    interned_.emplace(std::string(text), offset);
    return offset;
  }

  uint32_t AddChild(const uint32_t parent, const uint32_t name,
                    const WzNodeType type, const int64_t value) {
    const auto index = static_cast<uint32_t>(nodes_.size());
    nodes_.push_back({.name = name, .type = type, .value = value});
    TempNode& parent_node = nodes_[parent];
    if (parent_node.child_count == kChildCountMask) {
      throw std::runtime_error("a WZ node has more than 16M children");
    }
    if (parent_node.last_child == kNoNode) {
      parent_node.first_child = index;
    } else {
      nodes_[parent_node.last_child].next_sibling = index;
    }
    parent_node.last_child = index;
    ++parent_node.child_count;
    return index;
  }

  uint32_t Directory(const std::string& path) {
    if (const auto found = directories_.find(path);
        found != directories_.end()) {
      return found->second;
    }
    const size_t slash = path.rfind('/');
    const uint32_t parent = Directory(
        slash == std::string::npos ? std::string() : path.substr(0, slash));
    const uint32_t index =
        AddChild(parent,
                 Intern(slash == std::string::npos
                            ? std::string_view(path)
                            : std::string_view(path).substr(slash + 1)),
                 WzNodeType::kDirectory, 0);
    directories_.emplace(path, index);
    return index;
  }

  // Streams one .img.xml into the tree, keeping every element and attribute
  void Parse(const std::string_view xml, const uint32_t directory,
             const fs::path& path) {
    const char* cursor = xml.data();
    const char* const end = xml.data() + xml.size();
    std::vector<uint32_t> open;
    bool saw_root = false;
    Attributes attributes;
    auto fail = [&](std::string_view why) {
      throw std::runtime_error(std::format("{} at byte {} of {}", why,
                                           cursor - xml.data(), path.string()));
    };
    const auto skip_past = [&](std::string_view terminator) {
      const std::string_view rest(cursor, end - cursor);
      const size_t found = rest.find(terminator);
      if (found == std::string_view::npos) {
        fail(std::format("missing '{}'", terminator));
      }
      cursor += found + terminator.size();
    };
    while (true) {
      while (cursor < end && (*cursor == ' ' || *cursor == '\t' ||
                              *cursor == '\r' || *cursor == '\n')) {
        ++cursor;
      }
      if (cursor == end) {
        break;
      }
      if (*cursor != '<') {
        fail("expected '<'");
      }
      const std::string_view rest(cursor, end - cursor);
      if (rest.starts_with("<?")) {
        skip_past("?>");
        continue;
      }
      if (rest.starts_with("<!--")) {
        skip_past("-->");
        continue;
      }
      if (rest.starts_with("</")) {
        skip_past(">");
        if (open.empty()) {
          fail("unbalanced closing tag");
        } else {
          open.pop_back();
        }
        continue;
      }
      ++cursor;
      const char* tag_start = cursor;
      while (cursor < end && *cursor != ' ' && *cursor != '>' &&
             *cursor != '/') {
        ++cursor;
      }
      const std::string_view tag(tag_start, cursor - tag_start);
      attributes = Attributes{};
      bool self_closing = false;
      while (true) {
        while (cursor < end && *cursor == ' ') {
          ++cursor;
        }
        if (cursor == end) {
          fail("unterminated tag");
        }
        if (*cursor == '/') {
          if (cursor + 1 >= end || cursor[1] != '>') {
            fail("expected '/>'");
          }
          cursor += 2;
          self_closing = true;
          break;
        }
        if (*cursor == '>') {
          ++cursor;
          break;
        }
        const char* key_start = cursor;
        while (cursor < end && *cursor != '=') {
          ++cursor;
        }
        const std::string_view key(key_start, cursor - key_start);
        if (cursor + 1 >= end || cursor[1] != '"') {
          fail("expected '=\"'");
        }
        cursor += 2;
        const char* value_start = cursor;
        // The dump writes raw quotes inside values (Quest.wz/Say.img has
        // name=""0"), so only a quote followed by ' ', '/' or '>' closes one
        while (cursor < end &&
               (*cursor != '"' || (cursor + 1 != end && cursor[1] != ' ' &&
                                   cursor[1] != '/' && cursor[1] != '>'))) {
          ++cursor;
        }
        if (cursor == end) {
          fail("unterminated attribute");
        }
        const std::string_view value(value_start, cursor - value_start);
        ++cursor;
        if (key == "name") {
          if (!DecodeEntities(value, attributes.name)) {
            fail("bad entity in name");
          }
        } else if (key == "value") {
          if (!DecodeEntities(value, attributes.value)) {
            fail("bad entity in value");
          }
          attributes.has_value = true;
        } else if (key == "x") {
          attributes.x = value;
        } else if (key == "y") {
          attributes.y = value;
        } else if (key == "width") {
          attributes.width = value;
        } else if (key == "height") {
          attributes.height = value;
        }
      }
      uint32_t parent = directory;
      if (!open.empty()) {
        parent = open.back();
      } else if (saw_root) {
        fail("more than one root element");
      }
      WzNodeType type = WzNodeType::kNull;
      int64_t value = 0;
      if (tag == "imgdir") {
        type = WzNodeType::kDirectory;
      } else if (tag == "extended") {
        type = WzNodeType::kExtended;
      } else if (tag == "int" || tag == "short" || tag == "long") {
        type = WzNodeType::kInt;
        if (!ParseNumber(attributes.value, value)) {
          fail("bad integer");
        }
      } else if (tag == "float" || tag == "double") {
        type = WzNodeType::kDouble;
        double number = 0;
        if (!ParseNumber(attributes.value, number)) {
          fail("bad number");
        }
        value = std::bit_cast<int64_t>(number);
      } else if (tag == "string" || tag == "uol") {
        type = tag == "string" ? WzNodeType::kString : WzNodeType::kUol;
        value = Intern(attributes.value);
      } else if (tag == "vector") {
        type = WzNodeType::kVector;
        int32_t x = 0;
        int32_t y = 0;
        if (!ParseNumber(attributes.x, x) || !ParseNumber(attributes.y, y)) {
          fail("bad vector");
        }
        value = PackVector(x, y);
      } else if (tag == "canvas") {
        type = WzNodeType::kCanvas;
        int32_t width = 0;
        int32_t height = 0;
        if (!ParseNumber(attributes.width, width) ||
            !ParseNumber(attributes.height, height)) {
          fail("bad canvas size");
        }
        value = PackVector(width, height);
      } else if (tag == "sound") {
        type = WzNodeType::kSound;
      } else if (tag == "null") {
        type = WzNodeType::kNull;
      } else {
        fail(std::format("unknown tag <{}>", tag));
      }
      const uint32_t node =
          AddChild(parent, Intern(attributes.name), type, value);
      if (open.empty()) {
        saw_root = true;
      }
      if (!self_closing) {
        open.push_back(node);
      }
    }
    if (!open.empty()) {
      fail("unclosed element");
    }
    if (!saw_root) {
      fail("no root element");
    }
  }

  std::vector<TempNode> nodes_;
  std::string strings_;
  std::unordered_map<std::string, uint32_t> interned_;
  std::unordered_map<std::string, uint32_t> directories_;
};

}  // namespace

class WzPackageLoader {
 public:
  static bool ValidString(const char* strings, const uint32_t string_bytes,
                          const uint64_t offset) {
    if (offset + 4 > string_bytes) {
      return false;
    }
    uint32_t length = 0;
    std::memcpy(&length, strings + offset, sizeof(length));
    return offset + 4 + length <= string_bytes;
  }

  static bool ValidateAllNodes(const WzRawNode* nodes,
                               const uint32_t node_count, const char* strings,
                               const uint32_t string_bytes) {
    for (uint32_t i = 0; i < node_count; ++i) {
      const WzRawNode& node = nodes[i];
      const uint32_t count = node.child_count_and_type & kChildCountMask;
      const auto type =
          static_cast<WzNodeType>(node.child_count_and_type >> kTypeShift);
      if (!ValidString(strings, string_bytes, node.name) ||
          std::to_underlying(type) >
              std::to_underlying(WzNodeType::kExtended) ||
          (count > 0 && (node.first_child <= i ||
                         size_t{node.first_child} + count > node_count)) ||
          (i == 0 ? node.parent != kNoNode : node.parent >= i) ||
          ((type == WzNodeType::kString || type == WzNodeType::kUol) &&
           (node.value < 0 ||
            !ValidString(strings, string_bytes,
                         static_cast<uint64_t>(node.value))))) {
        return false;
      }
    }
    return true;
  }

  static bool Adopt(WzPackage& package, util::MappedFile mapping,
                    uint64_t* fingerprint, const bool validate_all) {
    const std::span<const std::byte> bytes = mapping.bytes();
    if (bytes.size() < sizeof(CacheHeader)) {
      return false;
    }
    const auto* base = reinterpret_cast<const char*>(bytes.data());
    CacheHeader header{};
    std::memcpy(&header, base, sizeof(header));
    if (header.magic != kMagic || header.format_version != kFormatVersion ||
        header.reserved != 0 || header.node_count == 0 ||
        header.string_bytes < 4 ||
        header.node_count >
            (bytes.size() - sizeof(header)) / sizeof(WzRawNode) ||
        bytes.size() - sizeof(header) -
                size_t{header.node_count} * sizeof(WzRawNode) !=
            header.string_bytes) {
      return false;
    }
    const auto* nodes =
        reinterpret_cast<const WzRawNode*>(base + sizeof(header));
    const char* strings =
        base + sizeof(header) + size_t{header.node_count} * sizeof(WzRawNode);
    const WzRawNode& root = nodes[0];
    const uint32_t root_count = root.child_count_and_type & kChildCountMask;
    const auto root_type =
        static_cast<WzNodeType>(root.child_count_and_type >> kTypeShift);
    if (!ValidString(strings, header.string_bytes, 0) ||
        !ValidString(strings, header.string_bytes, root.name) ||
        root_type != WzNodeType::kDirectory || root.parent != kNoNode ||
        root.value != 0 ||
        (root_count > 0 &&
         (root.first_child != 1 ||
          size_t{root.first_child} + root_count > header.node_count))) {
      return false;
    }
    if (validate_all && !ValidateAllNodes(nodes, header.node_count, strings,
                                          header.string_bytes)) {
      return false;
    }
    package.byte_size_ = bytes.size();
    package.nodes_ = nodes;
    package.node_count_ = header.node_count;
    package.strings_ = strings;
    package.string_bytes_ = header.string_bytes;
    package.mapping_ = std::move(mapping);
    *fingerprint = header.fingerprint;
    return true;
  }

  static bool LoadCache(WzPackage& package, const fs::path& path,
                        uint64_t* fingerprint, const bool validate_all) {
    std::optional<util::MappedFile> mapping = util::MappedFile::Open(path);
    return mapping &&
           Adopt(package, std::move(*mapping), fingerprint, validate_all);
  }

  // Written to .tmp and renamed, so a crash never leaves a partial cache
  static void WriteCache(const fs::path& path,
                         const std::vector<uint64_t>& storage,
                         const size_t bytes) {
    fs::create_directories(path.parent_path());
    fs::path temporary = path;
    temporary += ".tmp";
    {
      std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
      file.write(reinterpret_cast<const char*>(storage.data()),
                 static_cast<std::streamsize>(bytes));
      if (!file) {
        throw std::runtime_error(
            std::format("cannot write {}", temporary.string()));
      }
    }
    std::error_code error;
    fs::rename(temporary, path, error);
    if (error) {
      fs::remove(temporary, error);
      throw std::runtime_error(std::format(
          "cannot replace {} (is another LoneMS using it?)", path.string()));
    }
  }

  static WzPackage Open(const fs::path& source_dir, const fs::path& cache_dir,
                        const std::string_view name) {
    WzPackage package;
    package.name_ = name;
    const fs::path source = source_dir / name;
    fs::path cache = cache_dir / name;
    cache += ".bin";
    const bool has_source = fs::is_directory(source);
    SourceListing listing;
    uint64_t expected = 0;
    if (has_source) {
      listing = ListSourceFiles(source);
      expected = Fingerprint(listing);
    }
    uint64_t cached = 0;
    if (LoadCache(package, cache, &cached, false) &&
        (!has_source || cached == expected)) {
      package.cache_result_ = WzCacheResult::kLoaded;
      return package;
    }
    package.mapping_.reset();
    if (!has_source) {
      throw std::runtime_error(
          std::format("{} has no usable cache at {} and no XML at {}", name,
                      cache.string(), source.string()));
    }
    {
      Baker baker(name);
      for (const SourceEntry& file : listing.files) {
        baker.AddFile(source, listing.Relative(file));
      }
      const std::vector<uint64_t> storage = baker.Serialize(expected);
      WriteCache(cache, storage, Baker::SerializedSize(storage));
    }
    if (!LoadCache(package, cache, &cached, true) || cached != expected) {
      throw std::runtime_error(std::format("baked {} failed validation", name));
    }
    package.cache_result_ = WzCacheResult::kBaked;
    return package;
  }
};

WzPackage WzPackage::Open(const fs::path& source_dir, const fs::path& cache_dir,
                          const std::string_view name) {
  return WzPackageLoader::Open(source_dir, cache_dir, name);
}

std::string_view WzPackage::string(const uint32_t offset) const {
  uint32_t length = 0;
  std::memcpy(&length, strings_ + offset, sizeof(length));
  return {strings_ + offset + sizeof(length), length};
}

void WzPackage::ReleaseColdPages(const bool include_strings) const noexcept {
#ifdef _WIN32
  (void)include_strings;
#else
  if (!mapping_.has_value() || node_count_ == 0 || nodes_ == nullptr ||
      strings_ == nullptr) {
    return;
  }
  static const size_t page_size = [] noexcept -> size_t {
    const auto configured = sysconf(_SC_PAGESIZE);
    if (configured <= 0) {
      return 0;
    }
    const auto size = static_cast<size_t>(configured);
    return (size & (size - 1U)) == 0U ? size : 0;
  }();
  if (page_size == 0) {
    return;
  }
  const auto* raw_begin_ptr = reinterpret_cast<const char*>(nodes_ + 1);
  const char* raw_end_ptr =
      include_strings ? strings_ + string_bytes_
                      : reinterpret_cast<const char*>(nodes_ + node_count_);
  const auto raw_begin = reinterpret_cast<uintptr_t>(raw_begin_ptr);
  const auto raw_end = reinterpret_cast<uintptr_t>(raw_end_ptr);
  if (raw_begin >= raw_end ||
      raw_begin > std::numeric_limits<uintptr_t>::max() - (page_size - 1U)) {
    return;
  }
  const uintptr_t aligned_begin =
      (raw_begin + page_size - 1U) & ~(uintptr_t{page_size} - 1U);
  const uintptr_t aligned_end = raw_end & ~(uintptr_t{page_size} - 1U);
  if (aligned_begin < aligned_end) {
    const char* release_begin = raw_begin_ptr + (aligned_begin - raw_begin);
    static_cast<void>(madvise(const_cast<char*>(release_begin),
                              aligned_end - aligned_begin, MADV_DONTNEED));
  }
#endif
}

const WzRawNode& WzProperty::raw() const { return package_->node(index_); }

std::string_view WzProperty::name() const {
  return valid() ? package_->string(raw().name) : std::string_view();
}

WzNodeType WzProperty::type() const {
  return valid()
             ? static_cast<WzNodeType>(raw().child_count_and_type >> kTypeShift)
             : WzNodeType::kNull;
}

uint32_t WzProperty::child_count() const {
  return valid() ? raw().child_count_and_type & kChildCountMask : 0;
}

WzProperty WzProperty::child(const uint32_t position) const {
  if (position >= child_count()) {
    return {};
  }
  return {package_, raw().first_child + position};
}

WzProperty WzProperty::parent() const {
  if (!valid() || index_ == 0) {
    return {};
  }
  return {package_, raw().parent};
}

WzProperty WzProperty::operator[](std::string_view child_name) const {
  for (const WzProperty child : *this) {
    if (child.name() == child_name) {
      return child;
    }
  }
  return {};
}

WzProperty WzProperty::Resolve(std::string_view path) const {
  WzProperty current = *this;
  while (current && !path.empty()) {
    const size_t slash = path.find('/');
    const std::string_view part = path.substr(0, slash);
    path = slash == std::string_view::npos ? std::string_view()
                                           : path.substr(slash + 1);
    if (part == "..") {
      current = current.parent();
    } else if (!part.empty() && part != ".") {
      current = current[part];
    }
  }
  return current;
}

int64_t WzProperty::GetLong(const int64_t fallback) const {
  switch (type()) {
    case WzNodeType::kInt:
      return raw().value;
    case WzNodeType::kDouble:
      return static_cast<int64_t>(std::bit_cast<double>(raw().value));
    case WzNodeType::kString: {
      int64_t number = 0;
      return ParseNumber(GetString(), number) ? number : fallback;
    }
    default:
      return fallback;
  }
}

int32_t WzProperty::GetInt(const int32_t fallback) const {
  return static_cast<int32_t>(GetLong(fallback));
}

double WzProperty::GetDouble(const double fallback) const {
  switch (type()) {
    case WzNodeType::kInt:
      return static_cast<double>(raw().value);
    case WzNodeType::kDouble:
      return std::bit_cast<double>(raw().value);
    case WzNodeType::kString: {
      double number = 0;
      return ParseNumber(GetString(), number) ? number : fallback;
    }
    default:
      return fallback;
  }
}

std::string_view WzProperty::GetString(const std::string_view fallback) const {
  const WzNodeType node_type = type();
  if (node_type != WzNodeType::kString && node_type != WzNodeType::kUol) {
    return fallback;
  }
  return package_->string(static_cast<uint32_t>(raw().value));
}

WzVector WzProperty::GetVector() const {
  const WzNodeType node_type = type();
  if (node_type != WzNodeType::kVector && node_type != WzNodeType::kCanvas) {
    return {};
  }
  const auto bits = static_cast<uint64_t>(raw().value);
  return {.x = static_cast<int32_t>(static_cast<uint32_t>(bits)),
          .y = static_cast<int32_t>(static_cast<uint32_t>(bits >> 32))};
}

WzProperty::Iterator WzProperty::begin() const {
  return {package_, valid() ? raw().first_child : 0};
}

WzProperty::Iterator WzProperty::end() const {
  return {package_, valid() ? raw().first_child + child_count() : 0};
}

}  // namespace lonems::wz
