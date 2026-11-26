#include "game/mob/mob_skill_level_data.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <toml++/toml.hpp>
#include <utility>
#include <vector>

#include "util/load_error.h"
#include "util/toml_reader.h"
#include "wz/skill_info.h"
#include "wz/wz_package.h"

namespace lonems::game::mob {

namespace {

constexpr std::string_view kMobSkillLevelDataFile = "mob/mob_skill_level.toml";
constexpr std::string_view kMobSkillLevelRows = "level";
constexpr std::string_view kMobSkillLevelSkillKey = "skill";
constexpr std::string_view kMobSkillLevelLevelKey = "level";
constexpr std::string_view kMobSkillLevelLtKey = "lt";
constexpr std::string_view kMobSkillLevelRbKey = "rb";
constexpr int64_t kMobSkillLevelMaxId = std::numeric_limits<int16_t>::max();
constexpr int64_t kMobSkillLevelMinValue = std::numeric_limits<int32_t>::min();
constexpr int64_t kMobSkillLevelMaxValue = std::numeric_limits<int32_t>::max();
constexpr size_t kMobSkillLevelPointSize = 2;

#define LONEMS_MOB_SKILL_LEVEL_KEY(accessor, key) std::string_view(key),
constexpr std::array kMobSkillLevelKeys = {
    kMobSkillLevelSkillKey, kMobSkillLevelLevelKey, kMobSkillLevelLtKey,
    kMobSkillLevelRbKey,
    LONEMS_MOB_SKILL_LEVEL_INTS(LONEMS_MOB_SKILL_LEVEL_KEY)};
#undef LONEMS_MOB_SKILL_LEVEL_KEY

using MobSkillLevelReader = util::TomlReader<util::LoadError>;

[[nodiscard]] bool ReadMobSkillLevelPoint(MobSkillLevelReader& reader,
                                          const toml::table& row,
                                          const std::string_view key,
                                          wz::WzVector& out) {
  const toml::node* node = row.get(key);
  if (node == nullptr) {
    return true;
  }
  const toml::array* point = node->as_array();
  const std::optional<int64_t> x =
      point != nullptr && point->size() == kMobSkillLevelPointSize
          ? point->get(0)->value_exact<int64_t>()
          : std::nullopt;
  const std::optional<int64_t> y =
      x ? point->get(1)->value_exact<int64_t>() : std::nullopt;
  if (!x || !y || !std::in_range<int32_t>(*x) || !std::in_range<int32_t>(*y)) {
    reader.Error(*node, key, "must be [x, y]");
    return false;
  }
  out = wz::WzVector{.x = static_cast<int32_t>(*x),
                     .y = static_cast<int32_t>(*y)};
  return true;
}

[[nodiscard]] std::string_view MobSkillLevelRefusal(
    const wz::MobSkillLevelSupply supply) {
  switch (supply) {
    case wz::MobSkillLevelSupply::kSupplied:
      return "";
    case wz::MobSkillLevelSupply::kUnknownSkill:
      return "MobSkill.img has no such skill";
    case wz::MobSkillLevelSupply::kNoLevelSlot:
      return "the level is past the skill's last MobSkill.img level";
    case wz::MobSkillLevelSupply::kPopulated:
      return "MobSkill.img already gives this level values";
    case wz::MobSkillLevelSupply::kSuppliedTwice:
      return "the level is listed twice";
  }
  return "";
}

[[nodiscard]] bool LoadMobSkillLevelRow(MobSkillLevelReader& reader,
                                        const toml::table& row,
                                        wz::SkillInfo& skills) {
  reader.CheckKeys(row, kMobSkillLevelKeys, "[[level]]");
  const size_t errors_before = reader.error_count();
  const std::optional<int64_t> skill =
      reader.RequiredInt(row, kMobSkillLevelSkillKey, 1, kMobSkillLevelMaxId);
  const std::optional<int64_t> level =
      reader.RequiredInt(row, kMobSkillLevelLevelKey, 1, kMobSkillLevelMaxId);
  wz::MobSkillLevelData data;
#define LONEMS_MOB_SKILL_LEVEL_READ(accessor, key)                     \
  if (const std::optional<int32_t> value = reader.Int<int32_t>(        \
          row, key, kMobSkillLevelMinValue, kMobSkillLevelMaxValue)) { \
    data.accessor = *value;                                            \
  }
  LONEMS_MOB_SKILL_LEVEL_INTS(LONEMS_MOB_SKILL_LEVEL_READ)
#undef LONEMS_MOB_SKILL_LEVEL_READ
  const bool points =
      ReadMobSkillLevelPoint(reader, row, kMobSkillLevelLtKey, data.lt) &&
      ReadMobSkillLevelPoint(reader, row, kMobSkillLevelRbKey, data.rb);
  if (!skill || !level || !points || reader.error_count() != errors_before) {
    return false;
  }
  const wz::MobSkillLevelSupply supply = skills.SupplyMobSkillLevel(
      static_cast<int32_t>(*skill), static_cast<int32_t>(*level), data);
  if (supply != wz::MobSkillLevelSupply::kSupplied) {
    reader.Error(row, kMobSkillLevelSkillKey,
                 std::format("skill {} level {}: {}", *skill, *level,
                             MobSkillLevelRefusal(supply)));
    return false;
  }
  return true;
}

}  // namespace

std::filesystem::path MobSkillLevelPathFromEnvironment() {
  return util::DataPathFromEnvironment("LONEMS_MOB_SKILL_LEVEL_FILE",
                                       kMobSkillLevelDataFile);
}

MobSkillLevelLoadResult LoadMobSkillLevelData(const std::filesystem::path& path,
                                              wz::SkillInfo& skills) {
  MobSkillLevelLoadResult result;
  const std::string where = path.generic_string();
  MobSkillLevelReader reader(where, result.errors);
  const toml::parse_result parsed = toml::parse_file(where);
  if (!parsed) {
    reader.Error(parsed.error().source(), "", parsed.error().description());
    return result;
  }
  const toml::table& root = parsed.table();
  constexpr std::array kRootKeys = {kMobSkillLevelRows};
  reader.CheckKeys(root, kRootKeys, "the file");
  const toml::node* rows_node = root.get(kMobSkillLevelRows);
  if (rows_node == nullptr) {
    return result;
  }
  const toml::array* rows = rows_node->as_array();
  if (rows == nullptr) {
    reader.Error(*rows_node, kMobSkillLevelRows, "must be [[level]] tables");
    return result;
  }
  for (const toml::node& node : *rows) {
    const toml::table* row = node.as_table();
    if (row == nullptr) {
      reader.Error(node, kMobSkillLevelRows, "must be a [[level]] table");
      continue;
    }
    if (LoadMobSkillLevelRow(reader, *row, skills)) {
      ++result.level_count;
    }
  }
  return result;
}

}  // namespace lonems::game::mob
