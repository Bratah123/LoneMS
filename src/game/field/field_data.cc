#include "game/field/field_data.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <toml++/toml.hpp>
#include <tuple>
#include <utility>
#include <vector>

#include "wz/field_info.h"
#include "wz/npc_info.h"

namespace lonems::game::field {

namespace {

// Map.wz gives 6,647 of its 7,429 NPC lives rx0 = x - 50 and rx1 = x + 50
constexpr int32_t kDefaultNpcRange = 50;
// A position read off a sloped foothold can sit 1 below its integer line
constexpr int32_t kOnFootholdTolerance = 1;
// The most custom NPCs one field file may place
constexpr size_t kMaxFieldNpcs = 500;
// CNpc::Init 0xB64F60 reads x, cy, rx0 and rx1 as 16-bit values
constexpr int64_t kInt16Min = std::numeric_limits<int16_t>::min();
constexpr int64_t kInt16Max = std::numeric_limits<int16_t>::max();
constexpr int64_t kInt32Max = std::numeric_limits<int32_t>::max();

constexpr std::array<std::string_view, 2> kFileKeys = {"npc", "hide_npc"};
constexpr std::array<std::string_view, 6> kNpcKeys = {"id",   "x",   "y",
                                                      "flip", "rx0", "rx1"};
constexpr std::array<std::string_view, 1> kHideNpcKeys = {"id"};

std::string Path(const std::filesystem::path& path) {
  return path.generic_string();
}

class FileLoader {
 public:
  FileLoader(std::string path, std::vector<FieldDataLoadError>& errors,
             std::vector<std::string>& warnings)
      : path_(std::move(path)), errors_(errors), warnings_(warnings) {}

  void Error(const toml::source_region& source, const std::string_view key,
             std::string message) {
    errors_.push_back({.path = path_,
                       .line = static_cast<int32_t>(source.begin.line),
                       .key = std::string(key),
                       .message = std::move(message)});
  }
  void Error(const toml::node& node, const std::string_view key,
             std::string message) {
    Error(node.source(), key, std::move(message));
  }

  void Warn(const int32_t line, const std::string_view message) {
    warnings_.push_back(std::format("{}:{}: {}", path_, line, message));
  }

  [[nodiscard]] size_t error_count() const { return errors_.size(); }
  [[nodiscard]] const std::string& path() const { return path_; }

  void CheckKeys(const toml::table& table,
                 const std::span<const std::string_view> allowed,
                 const std::string_view where) {
    for (auto&& [key, node] : table) {
      if (!std::ranges::contains(allowed, key.str())) {
        std::string valid;
        for (const std::string_view name : allowed) {
          valid += valid.empty() ? "" : ", ";
          valid += name;
        }
        Error(node, key.str(),
              std::format("unknown key in {} (valid: {})", where, valid));
      }
    }
  }

  std::optional<int32_t> Int(const toml::table& table,
                             const std::string_view key, const int64_t min,
                             const int64_t max) {
    const toml::node* node = table.get(key);
    if (node == nullptr) {
      return std::nullopt;
    }
    const std::optional<int64_t> value = node->value_exact<int64_t>();
    if (!value) {
      Error(*node, key, "must be an integer");
      return std::nullopt;
    }
    if (*value < min || *value > max) {
      Error(*node, key,
            std::format("{} is out of range {}..{}", *value, min, max));
      return std::nullopt;
    }
    return static_cast<int32_t>(*value);
  }

  std::optional<bool> Bool(const toml::table& table,
                           const std::string_view key) {
    const toml::node* node = table.get(key);
    if (node == nullptr) {
      return std::nullopt;
    }
    const std::optional<bool> value = node->value_exact<bool>();
    if (!value) {
      Error(*node, key, "must be true or false");
    }
    return value;
  }

 private:
  std::string path_;
  std::vector<FieldDataLoadError>& errors_;
  std::vector<std::string>& warnings_;
};

const toml::array* RequireTableArray(FileLoader& loader,
                                     const toml::table& root,
                                     const std::string_view key) {
  const toml::node* node = root.get(key);
  if (node == nullptr) {
    return nullptr;
  }
  const toml::array* array = node->as_array();
  if (array == nullptr || !array->is_array_of_tables()) {
    loader.Error(*node, key,
                 std::format("must be written as [[{}]] sections", key));
    return nullptr;
  }
  return array;
}

bool RequireNpc(FileLoader& loader, const toml::node& node,
                const std::string_view key, const int32_t npc_id) {
  if (wz::NpcInfo::Get().GetNpcTemplate(npc_id) == nullptr) {
    loader.Error(node, key, std::format("npc {} is not in Npc.wz", npc_id));
    return false;
  }
  return true;
}

std::optional<FieldNpcPlacement> LoadNpc(
    FileLoader& loader, const wz::FieldTemplate& field_template,
    const toml::table& row) {
  const size_t errors = loader.error_count();
  loader.CheckKeys(row, kNpcKeys, "an [[npc]]");
  FieldNpcPlacement npc;
  npc.line = static_cast<int32_t>(row.source().begin.line);
  npc.inline_table = row.is_inline();
  const std::optional<int32_t> id = loader.Int(row, "id", 1, kInt32Max);
  const std::optional<int32_t> x = loader.Int(row, "x", kInt16Min, kInt16Max);
  const std::optional<int32_t> y = loader.Int(row, "y", kInt16Min, kInt16Max);
  if (!id || !x || !y) {
    std::string_view missing = "y";
    if (!id) {
      missing = "id";
    } else if (!x) {
      missing = "x";
    }
    loader.Error(row.source(), missing, "every [[npc]] needs an id, x and y");
    return std::nullopt;
  }
  npc.template_id = *id;
  npc.x = *x;
  npc.y = *y;
  RequireNpc(loader, *row.get("id"), "id", npc.template_id);
  npc.flip = loader.Bool(row, "flip").value_or(false);
  npc.rx0 = loader.Int(row, "rx0", kInt16Min, kInt16Max)
                .value_or(std::max<int32_t>(npc.x - kDefaultNpcRange,
                                            static_cast<int32_t>(kInt16Min)));
  npc.rx1 = loader.Int(row, "rx1", kInt16Min, kInt16Max)
                .value_or(std::min<int32_t>(npc.x + kDefaultNpcRange,
                                            static_cast<int32_t>(kInt16Max)));
  if (npc.rx0 > npc.rx1) {
    loader.Error(row.source(), "rx1", "is below rx0");
  }
  if (const std::optional<FootholdPoint> ground =
          GetFootholdUnderneath(field_template, npc.x, npc.y)) {
    npc.foothold = ground->foothold;
    npc.cy = ground->y;
  } else {
    loader.Error(row.source(), "y",
                 std::format("no foothold at or below ({}, {}) in field {}",
                             npc.x, npc.y, field_template.field_id()));
  }
  if (loader.error_count() != errors) {
    return std::nullopt;
  }
  return npc;
}

void LoadHiddenNpcs(FileLoader& loader, const wz::FieldTemplate& field_template,
                    const toml::table& root, FieldData& data) {
  const toml::array* rows = RequireTableArray(loader, root, "hide_npc");
  if (rows == nullptr) {
    return;
  }
  for (const toml::node& entry : *rows) {
    const toml::table& row = *entry.as_table();
    loader.CheckKeys(row, kHideNpcKeys, "a [[hide_npc]]");
    const std::optional<int32_t> id = loader.Int(row, "id", 1, kInt32Max);
    if (!id) {
      loader.Error(row.source(), "id", "every [[hide_npc]] needs an id");
      continue;
    }
    if (!RequireNpc(loader, *row.get("id"), "id", *id)) {
      continue;
    }
    if (std::ranges::contains(data.hidden_npcs, *id)) {
      loader.Error(*row.get("id"), "id",
                   std::format("npc {} is hidden twice", *id));
      continue;
    }
    const bool placed = std::ranges::any_of(
        field_template.lives(), [&](const wz::FieldLife& life) {
          return life.type == wz::LifeType::kNpc && life.id == *id;
        });
    if (!placed) {
      loader.Warn(static_cast<int32_t>(row.source().begin.line),
                  std::format("Map.wz places no npc {} in field {}", *id,
                              field_template.field_id()));
    }
    data.hidden_npcs.push_back(*id);
  }
  std::ranges::sort(data.hidden_npcs);
}

std::optional<FieldData> LoadFieldFile(FileLoader& loader,
                                       const wz::FieldTemplate& field_template,
                                       const toml::table& root) {
  const size_t errors = loader.error_count();
  loader.CheckKeys(root, kFileKeys, "a field file");
  FieldData data;
  data.field_id = field_template.field_id();
  data.path = loader.path();
  if (const toml::array* rows = RequireTableArray(loader, root, "npc")) {
    for (const toml::node& entry : *rows) {
      if (std::optional<FieldNpcPlacement> npc =
              LoadNpc(loader, field_template, *entry.as_table())) {
        data.npcs.push_back(*npc);
      }
    }
  }
  if (data.npcs.size() > kMaxFieldNpcs) {
    loader.Error(root.source(), "npc",
                 std::format("{} npcs pass the limit of {} per field",
                             data.npcs.size(), kMaxFieldNpcs));
  }
  LoadHiddenNpcs(loader, field_template, root, data);
  if (loader.error_count() == errors && data.npcs.empty() &&
      data.hidden_npcs.empty()) {
    loader.Warn(1, "the file places and hides nothing");
  }
  if (loader.error_count() != errors) {
    return std::nullopt;
  }
  return data;
}

std::optional<int32_t> FieldIdFromFileName(const std::filesystem::path& file) {
  const std::string stem = file.stem().string();
  int32_t field_id = 0;
  const auto [end, parsed] =
      std::from_chars(stem.data(), stem.data() + stem.size(), field_id);
  if (parsed != std::errc{} || end != stem.data() + stem.size() ||
      field_id < 0) {
    return std::nullopt;
  }
  return field_id;
}

std::optional<std::string> ReadText(const std::filesystem::path& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    return std::nullopt;
  }
  return std::string(std::istreambuf_iterator<char>(file),
                     std::istreambuf_iterator<char>());
}

std::expected<void, std::string> WriteText(const std::filesystem::path& path,
                                           const std::string_view text) {
  std::error_code error;
  std::filesystem::create_directories(path.parent_path(), error);
  std::filesystem::path temporary = path;
  temporary += ".tmp";
  {
    std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
    file << text;
    if (!file) {
      return std::unexpected(std::format("cannot write {}", Path(temporary)));
    }
  }
  std::filesystem::rename(temporary, path, error);
  if (error) {
    return std::unexpected(
        std::format("cannot replace {}: {}", Path(path), error.message()));
  }
  return {};
}

std::string_view TrimStart(const std::string_view line) {
  const size_t first = line.find_first_not_of(" \t\r");
  return first == std::string_view::npos ? std::string_view{}
                                         : line.substr(first);
}

}  // namespace

wz::FieldLife FieldNpcPlacement::MakeLife() const {
  wz::FieldLife life;
  life.type = wz::LifeType::kNpc;
  life.id = template_id;
  life.x = static_cast<int16_t>(x);
  life.y = static_cast<int16_t>(y);
  life.cy = static_cast<int16_t>(cy);
  life.fh = static_cast<int16_t>(foothold);
  life.rx0 = static_cast<int16_t>(rx0);
  life.rx1 = static_cast<int16_t>(rx1);
  life.flip = flip;
  return life;
}

bool FieldData::IsNpcHidden(const int32_t template_id) const {
  return std::ranges::binary_search(hidden_npcs, template_id);
}

FieldDataInfo::FieldDataInfo(std::vector<FieldData> fields)
    : fields_(std::move(fields)) {
  std::ranges::sort(fields_, {}, &FieldData::field_id);
  fields_.shrink_to_fit();
  field_ids_.resize(fields_.size());
  for (size_t i = 0; i < fields_.size(); ++i) {
    field_ids_[i] = fields_[i].field_id;
  }
  field_ids_.shrink_to_fit();
}

const FieldData* FieldDataInfo::GetField(const int32_t field_id) const {
  const auto found = std::ranges::lower_bound(field_ids_, field_id);
  if (found == field_ids_.end() || *found != field_id) {
    return nullptr;
  }
  return &fields_[static_cast<size_t>(found - field_ids_.begin())];
}

size_t FieldDataInfo::npc_count() const {
  size_t count = 0;
  for (const FieldData& field : fields_) {
    count += field.npcs.size();
  }
  return count;
}

std::string FieldDataLoadError::ToString() const {
  return std::format("{}:{}: {}: {}", path, line, key, message);
}

std::optional<FootholdPoint> GetFootholdUnderneath(
    const wz::FieldTemplate& field_template, const int32_t x, const int32_t y) {
  const std::span<const uint16_t> candidates =
      field_template.FootholdCandidatesAtX(x);
  if (candidates.empty()) {
    return std::nullopt;
  }
  const wz::StaticFoothold* const footholds = field_template.footholds().data();
  bool has_best = false;
  int32_t best_fh = 0;
  int32_t best_y = 0;
  for (const uint16_t index : candidates) {
    const wz::StaticFoothold& foothold = footholds[index];
    const auto [left, right] = std::minmax(foothold.x1, foothold.x2);
    if (x < left || x > right) {
      continue;
    }
    int32_t ground = foothold.y1;
    if (foothold.y1 != foothold.y2) {
      const auto [min_y, max_y] = std::minmax(foothold.y1, foothold.y2);
      if (int64_t{max_y} + kOnFootholdTolerance < y ||
          (has_best && min_y >= best_y)) {
        continue;
      }
      const int64_t rise = int64_t{foothold.y2} - foothold.y1;
      const int64_t run = int64_t{foothold.x2} - foothold.x1;
      ground =
          static_cast<int32_t>(foothold.y1 + (rise * (x - foothold.x1)) / run);
    }
    if (ground + kOnFootholdTolerance < y) {
      continue;
    }
    if (!has_best || ground < best_y) {
      has_best = true;
      best_fh = foothold.sn;
      best_y = ground;
    }
  }
  if (!has_best) {
    return std::nullopt;
  }
  return FootholdPoint{.foothold = best_fh, .y = best_y};
}

std::vector<wz::FieldLife> PlacedNpcs(const wz::FieldTemplate& field_template,
                                      const FieldData* data) {
  std::vector<wz::FieldLife> lives;
  for (const wz::FieldLife& life : field_template.lives()) {
    if (life.type == wz::LifeType::kNpc && !life.hide &&
        (data == nullptr || !data->IsNpcHidden(life.id))) {
      lives.push_back(life);
    }
  }
  if (data != nullptr) {
    for (const FieldNpcPlacement& npc : data->npcs) {
      lives.push_back(npc.MakeLife());
    }
  }
  return lives;
}

std::filesystem::path FieldDataRootFromEnvironment() {
  if (const char* field = std::getenv("LONEMS_FIELD_DIR");
      field != nullptr && *field != '\0') {
    return field;
  }
  const char* data = std::getenv("LONEMS_DATA_DIR");
  const std::filesystem::path root =
      data != nullptr && *data != '\0' ? data : LONEMS_DATA_DIR;
  return root / "field";
}

FieldDataLoadResult LoadFieldDataInfo(const std::filesystem::path& root) {
  FieldDataLoadResult result;
  std::error_code error;
  if (!std::filesystem::is_directory(root, error)) {
    result.warnings.push_back(std::format(
        "{}: the field folder does not exist, so no field adds NPCs",
        Path(root)));
    return result;
  }
  std::vector<std::filesystem::path> files;
  for (const auto& entry : std::filesystem::directory_iterator(root, error)) {
    if (entry.is_regular_file() && entry.path().extension() == ".toml") {
      files.push_back(entry.path());
    }
  }
  std::ranges::sort(files);
  std::vector<FieldData> fields;
  for (const std::filesystem::path& file : files) {
    FileLoader loader(Path(file), result.errors, result.warnings);
    const std::optional<int32_t> field_id = FieldIdFromFileName(file);
    if (!field_id) {
      loader.Error(toml::source_region{}, "",
                   "the file name must be the field id, like 100000000.toml");
      continue;
    }
    const wz::FieldTemplate* field_template =
        wz::FieldInfo::Get().GetField(*field_id);
    if (field_template == nullptr) {
      loader.Error(toml::source_region{}, "",
                   std::format("field {} is not in Map.wz", *field_id));
      continue;
    }
    toml::parse_result parsed = toml::parse_file(Path(file));
    if (!parsed) {
      const toml::parse_error& parse_error = parsed.error();
      loader.Error(parse_error.source(), "",
                   std::string(parse_error.description()));
      continue;
    }
    if (std::optional<FieldData> data =
            LoadFieldFile(loader, *field_template, parsed.table())) {
      fields.push_back(std::move(*data));
    }
  }
  if (result.errors.empty()) {
    result.info = std::make_shared<const FieldDataInfo>(std::move(fields));
  }
  return result;
}

std::filesystem::path FieldDataPath(const std::filesystem::path& root,
                                    const int32_t field_id) {
  return root / std::format("{}.toml", field_id);
}

std::expected<std::optional<std::string>, std::string> AppendFieldNpc(
    const std::filesystem::path& root, const int32_t field_id,
    const FieldNpcEntry& entry) {
  const std::filesystem::path path = FieldDataPath(root, field_id);
  std::optional<std::string> before = ReadText(path);
  std::string text = before.value_or("");
  if (!text.empty() && !text.ends_with('\n')) {
    text += '\n';
  }
  if (!text.empty()) {
    text += '\n';
  }
  text += std::format("[[npc]]\nid = {}\nx = {}\ny = {}\nflip = {}\n",
                      entry.template_id, entry.x, entry.y,
                      entry.flip ? "true" : "false");
  if (auto written = WriteText(path, text); !written) {
    return std::unexpected(written.error());
  }
  return before;
}

std::expected<std::optional<std::string>, std::string> RemoveFieldNpc(
    const std::filesystem::path& root, const int32_t field_id,
    const FieldNpcPlacement& placement) {
  const std::filesystem::path path = FieldDataPath(root, field_id);
  std::optional<std::string> before = ReadText(path);
  if (!before) {
    return std::unexpected(std::format("{} does not exist", Path(path)));
  }
  if (placement.inline_table) {
    return std::unexpected(
        "the npc is an inline table: write it as [[npc]] to remove it here");
  }
  toml::parse_result parsed = toml::parse(*before, Path(path));
  if (!parsed) {
    return std::unexpected(std::format("{} no longer parses", Path(path)));
  }
  const toml::array* rows = parsed.table()["npc"].as_array();
  bool matches = false;
  if (rows != nullptr) {
    for (const toml::node& entry : *rows) {
      const toml::table* row = entry.as_table();
      if (row == nullptr ||
          std::cmp_not_equal(row->source().begin.line, placement.line)) {
        continue;
      }
      matches = (*row)["id"].value<int64_t>() == placement.template_id &&
                (*row)["x"].value<int64_t>() == placement.x &&
                (*row)["y"].value<int64_t>() == placement.y;
    }
  }
  if (!matches) {
    return std::unexpected(std::format(
        "{} changed since it was loaded: !reload fields first", Path(path)));
  }
  std::vector<std::string> lines;
  std::istringstream stream(*before);
  for (std::string line; std::getline(stream, line);) {
    lines.push_back(std::move(line));
  }
  const auto first = static_cast<size_t>(placement.line - 1);
  if (first >= lines.size()) {
    return std::unexpected(
        std::format("{} is shorter than expected", Path(path)));
  }
  size_t last = first + 1;
  while (last < lines.size()) {
    const std::string_view trimmed = TrimStart(lines[last]);
    if (trimmed.starts_with('[') || trimmed.starts_with('#')) {
      break;
    }
    ++last;
  }
  lines.erase(lines.begin() + static_cast<std::ptrdiff_t>(first),
              lines.begin() + static_cast<std::ptrdiff_t>(last));
  if (first == lines.size()) {
    while (!lines.empty() && TrimStart(lines.back()).empty()) {
      lines.pop_back();
    }
  }
  std::string text;
  for (const std::string& line : lines) {
    text += line;
    text += '\n';
  }
  if (auto written = WriteText(path, text); !written) {
    return std::unexpected(written.error());
  }
  return before;
}

void RestoreFieldData(const std::filesystem::path& root, const int32_t field_id,
                      const std::optional<std::string>& text) {
  const std::filesystem::path path = FieldDataPath(root, field_id);
  if (text) {
    std::ignore = WriteText(path, *text);
    return;
  }
  std::error_code error;
  std::filesystem::remove(path, error);
}

}  // namespace lonems::game::field
