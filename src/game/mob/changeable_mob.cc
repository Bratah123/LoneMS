#include "game/mob/changeable_mob.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <toml++/toml.hpp>
#include <utility>
#include <vector>

#include "game/character/character_stat.h"
#include "game/mob/mob.h"
#include "util/numeric.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

namespace {

constexpr std::string_view kChangeableMobDataFile = "mob/changeable_mob.toml";
constexpr std::string_view kChangeableMobNormalRows = "normal";
constexpr std::string_view kChangeableMobBossRows = "boss";
// Mob.wz changeableMob_Type of the bosses that take the boss rows
constexpr std::string_view kPartyQuestBossType = "partyQuestBoss";
constexpr size_t kMaxChangeableMobRows = 64;
// Scaled templates one run keeps, one per changeableMob template it spawned
constexpr size_t kMaxChangeableMobTemplates = 64;
constexpr int64_t kMaxChangeableMobHp = int64_t{1} << 40;
constexpr int64_t kMaxChangeableMobStat = 1'000'000'000;

ChangeableMobTable& MutableChangeableMobTable() {
  static ChangeableMobTable table;
  return table;
}

std::optional<int64_t> ReadChangeableMobInt(const toml::table& row,
                                            const std::string_view field,
                                            const int64_t min,
                                            const int64_t max,
                                            const std::string& where,
                                            std::vector<std::string>& errors) {
  const std::optional<int64_t> value = row[field].value_exact<int64_t>();
  if (!value || *value < min || *value > max) {
    errors.push_back(std::format("{}:{}: {} must be an integer in {}..{}",
                                 where, row.source().begin.line, field, min,
                                 max));
    return std::nullopt;
  }
  return value;
}

std::vector<ChangeableMobRow> ReadChangeableMobRows(
    const toml::table& root, const std::string_view key,
    const std::string& where, std::vector<std::string>& errors) {
  std::vector<ChangeableMobRow> rows;
  const toml::array* list = root[key].as_array();
  if (list == nullptr) {
    errors.push_back(std::format("{}: [[{}]] rows are required", where, key));
    return rows;
  }
  if (list->size() > kMaxChangeableMobRows) {
    errors.push_back(std::format("{}: at most {} [[{}]] rows", where,
                                 kMaxChangeableMobRows, key));
    return rows;
  }
  for (const toml::node& node : *list) {
    const toml::table* row = node.as_table();
    if (row == nullptr) {
      errors.push_back(std::format("{}: [[{}]] holds a non-table", where, key));
      continue;
    }
    const size_t errors_before = errors.size();
    const auto read = [&](const std::string_view field, const int64_t min,
                          const int64_t max) {
      return ReadChangeableMobInt(*row, field, min, max, where, errors)
          .value_or(0);
    };
    ChangeableMobRow parsed;
    parsed.level = static_cast<int32_t>(read("level", 1, character::kMaxLevel));
    parsed.stats.max_hp = read("max_hp", 1, kMaxChangeableMobHp);
    parsed.stats.max_mp =
        static_cast<int32_t>(read("max_mp", 0, kMaxChangeableMobStat));
    parsed.stats.exp =
        static_cast<int32_t>(read("exp", 0, kMaxChangeableMobStat));
    parsed.stats.pa_damage =
        static_cast<int32_t>(read("pad", 0, kMaxChangeableMobStat));
    parsed.stats.ma_damage =
        static_cast<int32_t>(read("mad", 0, kMaxChangeableMobStat));
    parsed.stats.pd_rate = static_cast<int32_t>(read("pdr", 0, 100));
    parsed.stats.md_rate = static_cast<int32_t>(read("mdr", 0, 100));
    parsed.stats.acc =
        static_cast<int32_t>(read("acc", 0, kMaxChangeableMobStat));
    parsed.stats.eva =
        static_cast<int32_t>(read("eva", 0, kMaxChangeableMobStat));
    if (errors.size() == errors_before) {
      rows.push_back(parsed);
    }
  }
  std::ranges::sort(rows, {}, &ChangeableMobRow::level);
  if (std::ranges::adjacent_find(rows, {}, &ChangeableMobRow::level) !=
      rows.end()) {
    errors.push_back(
        std::format("{}: two [[{}]] rows share a level", where, key));
  }
  return rows;
}

}  // namespace

ChangeableMobLoadResult ChangeableMobTable::Load(
    const std::filesystem::path& path) {
  ChangeableMobLoadResult result;
  const std::string where = path.generic_string();
  toml::parse_result parsed = toml::parse_file(where);
  if (!parsed) {
    result.errors.push_back(std::format("{}:{}: {}", where,
                                        parsed.error().source().begin.line,
                                        parsed.error().description()));
    return result;
  }
  const toml::table root = std::move(parsed).table();
  ChangeableMobTable table;
  table.normal_ = ReadChangeableMobRows(root, kChangeableMobNormalRows, where,
                                        result.errors);
  table.boss_ =
      ReadChangeableMobRows(root, kChangeableMobBossRows, where, result.errors);
  if (result.errors.empty()) {
    result.row_count = table.normal_.size() + table.boss_.size();
    MutableChangeableMobTable() = std::move(table);
  }
  return result;
}

const ChangeableMobTable& ChangeableMobTable::Get() {
  return MutableChangeableMobTable();
}

std::span<const ChangeableMobRow> ChangeableMobTable::rows(
    const ChangeableMobKind kind) const {
  return kind == ChangeableMobKind::kPartyQuestBoss ? boss_ : normal_;
}

const ChangeableMobRow* ChangeableMobTable::Find(const ChangeableMobKind kind,
                                                 const int32_t level) const {
  const std::span<const ChangeableMobRow> list = rows(kind);
  if (list.empty()) {
    return nullptr;
  }
  const auto above =
      std::ranges::upper_bound(list, level, {}, &ChangeableMobRow::level);
  return above == list.begin() ? &list.front() : &*std::prev(above);
}

std::filesystem::path ChangeableMobPathFromEnvironment() {
  const char* data = std::getenv("LONEMS_DATA_DIR");
  const std::filesystem::path root =
      data != nullptr && *data != '\0' ? data : LONEMS_DATA_DIR;
  return root / kChangeableMobDataFile;
}

ChangeableMobKind ChangeableMobKindOf(const wz::MobTemplate& mob_template) {
  return mob_template.changeable_mob_type() == kPartyQuestBossType
             ? ChangeableMobKind::kPartyQuestBoss
             : ChangeableMobKind::kNormal;
}

std::shared_ptr<const wz::MobTemplate> ChangeableMobScaler::Scale(
    const wz::MobTemplate& base) {
  if (base.changeable_mob() == 0) {
    return nullptr;
  }
  const auto cached = std::ranges::find(
      cache_, base.template_id(),
      &std::pair<int32_t, std::shared_ptr<const wz::MobTemplate>>::first);
  if (cached != cache_.end()) {
    return cached->second;
  }
  const ChangeableMobKind kind = modifiers_.use_boss_flag && base.boss() != 0
                                     ? ChangeableMobKind::kPartyQuestBoss
                                     : ChangeableMobKindOf(base);
  const ChangeableMobRow* row = ChangeableMobTable::Get().Find(kind, level_);
  if (row == nullptr) {
    return nullptr;
  }
  wz::MobScaledStats stats = row->stats;
  stats.level = level_;
  stats.max_hp += stats.max_hp * modifiers_.hp_rate / util::kPercent;
  const auto raise_attack = [this](const int32_t attack) {
    return util::ClampToInt32(
        attack + int64_t{attack} * modifiers_.attack_rate / util::kPercent);
  };
  stats.pa_damage = raise_attack(stats.pa_damage);
  stats.ma_damage = raise_attack(stats.ma_damage);
  stats.pd_rate += modifiers_.defense_rate;
  stats.md_rate += modifiers_.defense_rate;
  std::shared_ptr<const wz::MobTemplate> scaled =
      MakeOwnedMobTemplate(base.WithScaledStats(stats), {});
  if (cache_.size() < kMaxChangeableMobTemplates) {
    cache_.emplace_back(base.template_id(), scaled);
  }
  return scaled;
}

}  // namespace lonems::game::mob
