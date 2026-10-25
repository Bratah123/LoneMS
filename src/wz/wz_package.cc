#include "wz/wz_package.h"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

namespace lonems::wz {

namespace fs = std::filesystem;

namespace {

static_assert(std::endian::native == std::endian::little,
              "the WZ cache format is little-endian");
static_assert(sizeof(WzRawNode) == 24);

constexpr uint64_t kMagic = 0x5A57534D454E4F4CULL;
constexpr uint32_t kFormatVersion = 1;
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

constexpr uint32_t PackChildCountAndType(uint32_t count, WzNodeType type) {
  return (count & kChildCountMask) |
         (static_cast<uint32_t>(type) << kTypeShift);
}

constexpr int64_t PackVector(int32_t x, int32_t y) {
  return static_cast<int64_t>(
      (static_cast<uint64_t>(static_cast<uint32_t>(y)) << 32) |
      static_cast<uint32_t>(x));
}

class Fnv1a {
 public:
  void Add(std::string_view bytes) {
    for (const char byte : bytes) {
      hash_ = (hash_ ^ static_cast<uint8_t>(byte)) * 0x100000001B3ULL;
    }
  }
  void Add(uint64_t value) {
    std::array<char, sizeof(value)> bytes{};
    std::memcpy(bytes.data(), &value, sizeof(value));
    Add(std::string_view(bytes.data(), bytes.size()));
  }
  [[nodiscard]] uint64_t value() const { return hash_; }

 private:
  uint64_t hash_ = 0xCBF29CE484222325ULL;
};

struct SourceFile {
  fs::path path;
  std::string relative;
};

std::vector<SourceFile> ListSourceFiles(const fs::path& source_dir) {
  std::vector<SourceFile> files;
  for (const fs::directory_entry& entry :
       fs::recursive_directory_iterator(source_dir)) {
    if (entry.is_regular_file() && entry.path().extension() == ".xml") {
      files.push_back(
          {.path = entry.path(),
           .relative =
               fs::relative(entry.path(), source_dir).generic_string()});
    }
  }
  std::ranges::sort(files, {}, &SourceFile::relative);
  return files;
}

// MinGW's fs::last_write_time has 1 s resolution; Win32 gives 100 ns.
std::pair<uint64_t, uint64_t> SizeAndWriteTime(const fs::path& path) {
#ifdef _WIN32
  WIN32_FILE_ATTRIBUTE_DATA data{};
  if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data) == 0) {
    throw std::runtime_error(std::format("cannot stat {}", path.string()));
  }
  return {(uint64_t{data.nFileSizeHigh} << 32) | data.nFileSizeLow,
          (uint64_t{data.ftLastWriteTime.dwHighDateTime} << 32) |
              data.ftLastWriteTime.dwLowDateTime};
#else
  return {static_cast<uint64_t>(fs::file_size(path)),
          static_cast<uint64_t>(
              fs::last_write_time(path).time_since_epoch().count())};
#endif
}

uint64_t Fingerprint(const std::vector<SourceFile>& files) {
  Fnv1a hash;
  hash.Add(uint64_t{kFormatVersion});
  for (const SourceFile& file : files) {
    const auto [size, write_time] = SizeAndWriteTime(file.path);
    hash.Add(file.relative);
    hash.Add(size);
    hash.Add(write_time);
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

void AppendUtf8(std::string& out, uint32_t code_point) {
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

bool DecodeEntities(std::string_view raw, std::string& out) {
  out.clear();
  for (size_t i = 0; i < raw.size(); ++i) {
    if (raw[i] != '&') {
      out += raw[i];
      continue;
    }
    const size_t end = raw.find(';', i);
    if (end == std::string_view::npos) {
      return false;
    }
    const std::string_view entity = raw.substr(i + 1, end - i - 1);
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
    } else if (entity.starts_with('#')) {
      const bool hex =
          entity.size() > 1 && (entity[1] == 'x' || entity[1] == 'X');
      const std::string_view digits = entity.substr(hex ? 2 : 1);
      uint32_t code_point = 0;
      const auto [ptr, error] =
          std::from_chars(digits.data(), digits.data() + digits.size(),
                          code_point, hex ? 16 : 10);
      if (error != std::errc{} || ptr != digits.data() + digits.size()) {
        return false;
      }
      AppendUtf8(out, code_point);
    } else {
      return false;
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
bool ParseNumber(std::string_view text, T& out) {
  const auto [ptr, error] =
      std::from_chars(text.data(), text.data() + text.size(), out);
  return error == std::errc{} && ptr == text.data() + text.size();
}

class Baker {
 public:
  explicit Baker(std::string_view package_name) {
    strings_.append(4, '\0');
    nodes_.push_back(
        {.name = Intern(package_name), .type = WzNodeType::kDirectory});
    directories_.emplace("", 0);
  }

  void AddFile(const SourceFile& file) {
    const std::string contents = ReadFile(file.path);
    const size_t slash = file.relative.rfind('/');
    const uint32_t directory =
        Directory(slash == std::string::npos ? std::string()
                                             : file.relative.substr(0, slash));
    Parse(contents, directory, file.path);
  }

  [[nodiscard]] std::vector<uint64_t> Serialize(uint64_t fingerprint) const {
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

  uint32_t Intern(std::string_view text) {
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

  uint32_t AddChild(uint32_t parent, uint32_t name, WzNodeType type,
                    int64_t value) {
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

  // Streams one dumped .img.xml: canvas and sound children (sprite and audio
  // metadata the server never reads) are skipped so the cache stays small.
  void Parse(std::string_view xml, uint32_t directory, const fs::path& path) {
    const char* cursor = xml.data();
    const char* const end = xml.data() + xml.size();
    std::vector<uint32_t> open;
    int skipped_depth = 0;
    bool saw_root = false;
    Attributes attributes;
    auto fail = [&](std::string_view why) {
      throw std::runtime_error(std::format("{} at byte {} of {}", why,
                                           cursor - xml.data(), path.string()));
    };
    auto skip_past = [&](std::string_view terminator) {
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
        if (skipped_depth > 0) {
          --skipped_depth;
        } else if (open.empty()) {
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
        while (cursor < end && *cursor != '"') {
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
      if (skipped_depth > 0) {
        skipped_depth += self_closing ? 0 : 1;
        continue;
      }
      uint32_t parent = directory;
      if (!open.empty()) {
        parent = open.back();
      } else if (saw_root) {
        fail("more than one root element");
      }
      WzNodeType type = WzNodeType::kNull;
      int64_t value = 0;
      bool keep_children = false;
      if (tag == "imgdir") {
        type = WzNodeType::kDirectory;
        keep_children = true;
      } else if (tag == "extended") {
        type = WzNodeType::kExtended;
        keep_children = true;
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
        if (keep_children) {
          open.push_back(node);
        } else {
          skipped_depth = 1;
        }
      }
    }
    if (!open.empty() || skipped_depth != 0) {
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
  static bool Adopt(WzPackage& package, std::vector<uint64_t> storage,
                    size_t bytes, uint64_t* fingerprint) {
    if (bytes < sizeof(CacheHeader)) {
      return false;
    }
    const char* base = reinterpret_cast<const char*>(storage.data());
    CacheHeader header{};
    std::memcpy(&header, base, sizeof(header));
    if (header.magic != kMagic || header.format_version != kFormatVersion ||
        header.node_count == 0 ||
        bytes != sizeof(header) +
                     size_t{header.node_count} * sizeof(WzRawNode) +
                     header.string_bytes) {
      return false;
    }
    const auto* nodes =
        reinterpret_cast<const WzRawNode*>(base + sizeof(header));
    const char* strings =
        base + sizeof(header) + size_t{header.node_count} * sizeof(WzRawNode);
    auto valid_string = [&](uint64_t offset) {
      if (offset + 4 > header.string_bytes) {
        return false;
      }
      uint32_t length = 0;
      std::memcpy(&length, strings + offset, sizeof(length));
      return offset + 4 + length <= header.string_bytes;
    };
    for (uint32_t i = 0; i < header.node_count; ++i) {
      const WzRawNode& node = nodes[i];
      const uint32_t count = node.child_count_and_type & kChildCountMask;
      const auto type =
          static_cast<WzNodeType>(node.child_count_and_type >> kTypeShift);
      if (!valid_string(node.name) ||
          static_cast<uint8_t>(type) >
              static_cast<uint8_t>(WzNodeType::kExtended) ||
          (count > 0 &&
           (node.first_child <= i ||
            size_t{node.first_child} + count > header.node_count)) ||
          (i > 0 && node.parent >= i) ||
          ((type == WzNodeType::kString || type == WzNodeType::kUol) &&
           (node.value < 0 ||
            !valid_string(static_cast<uint64_t>(node.value))))) {
        return false;
      }
    }
    package.storage_ = std::move(storage);
    package.byte_size_ = bytes;
    package.nodes_ = nodes;
    package.node_count_ = header.node_count;
    package.strings_ = strings;
    package.string_bytes_ = header.string_bytes;
    *fingerprint = header.fingerprint;
    return true;
  }

  static bool LoadCache(WzPackage& package, const fs::path& path,
                        uint64_t* fingerprint) {
    std::error_code error;
    const auto bytes = static_cast<size_t>(fs::file_size(path, error));
    if (error) {
      return false;
    }
    std::ifstream file(path, std::ios::binary);
    std::vector<uint64_t> storage((bytes + 7) / 8);
    if (!file.read(reinterpret_cast<char*>(storage.data()),
                   static_cast<std::streamsize>(bytes))) {
      return false;
    }
    return Adopt(package, std::move(storage), bytes, fingerprint);
  }

  static void WriteCache(const fs::path& path,
                         const std::vector<uint64_t>& storage, size_t bytes) {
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
    fs::rename(temporary, path);
  }

  static WzPackage Open(const fs::path& source_dir, const fs::path& cache_dir,
                        std::string_view name) {
    WzPackage package;
    package.name_ = name;
    const fs::path source = source_dir / name;
    fs::path cache = cache_dir / name;
    cache += ".bin";
    const bool has_source = fs::is_directory(source);
    std::vector<SourceFile> files;
    uint64_t expected = 0;
    if (has_source) {
      files = ListSourceFiles(source);
      expected = Fingerprint(files);
    }
    uint64_t cached = 0;
    if (LoadCache(package, cache, &cached) &&
        (!has_source || cached == expected)) {
      package.cache_result_ = WzCacheResult::kLoaded;
      return package;
    }
    if (!has_source) {
      throw std::runtime_error(
          std::format("{} has no usable cache at {} and no XML at {}", name,
                      cache.string(), source.string()));
    }
    Baker baker(name);
    for (const SourceFile& file : files) {
      baker.AddFile(file);
    }
    std::vector<uint64_t> storage = baker.Serialize(expected);
    const size_t bytes = Baker::SerializedSize(storage);
    WriteCache(cache, storage, bytes);
    if (!Adopt(package, std::move(storage), bytes, &cached)) {
      throw std::runtime_error(std::format("baked {} failed validation", name));
    }
    package.cache_result_ = WzCacheResult::kBaked;
    return package;
  }
};

WzPackage WzPackage::Open(const fs::path& source_dir, const fs::path& cache_dir,
                          std::string_view name) {
  return WzPackageLoader::Open(source_dir, cache_dir, name);
}

std::string_view WzPackage::string(uint32_t offset) const {
  uint32_t length = 0;
  std::memcpy(&length, strings_ + offset, sizeof(length));
  return {strings_ + offset + sizeof(length), length};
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

WzProperty WzProperty::child(uint32_t position) const {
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

int64_t WzProperty::GetLong(int64_t fallback) const {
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

int32_t WzProperty::GetInt(int32_t fallback) const {
  return static_cast<int32_t>(GetLong(fallback));
}

double WzProperty::GetDouble(double fallback) const {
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

std::string_view WzProperty::GetString(std::string_view fallback) const {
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
