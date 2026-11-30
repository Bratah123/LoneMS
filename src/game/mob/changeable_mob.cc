#include "game/mob/changeable_mob.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <iterator>
#include <limits>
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
#include "server/server_settings.h"
#include "util/numeric.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

namespace {

constexpr std::string_view kChangeableMobDataFile = "mob/changeable_mob.toml";
constexpr std::string_view kChangeableMobNormalRows = "normal";
constexpr std::string_view kChangeableMobBossRows = "boss";
constexpr std::string_view kChangeableMobBuffedNormalRows = "buffed_normal";
constexpr std::string_view kChangeableMobBuffedBossRows = "buffed_boss";
constexpr std::string_view kChangeableMobTypedRows = "typed";
constexpr std::string_view kChangeableMobBossKind = "boss";
constexpr std::string_view kChangeableMobEscortKind = "escort";
constexpr std::string_view kChangeableMobNormalKind = "normal";
constexpr size_t kMaxChangeableMobTyped = 128;
constexpr int64_t kMaxChangeableMobRate = 100'000;
// Mob.wz changeableMob_Type of the bosses that take the boss rows
constexpr std::string_view kPartyQuestBossType = "partyQuestBoss";
constexpr size_t kMaxChangeableMobRows = 64;
// Scaled templates one run keeps, one per scaled template it spawned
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

std::optional<ChangeableMobKind> ReadChangeableMobKind(
    const toml::table& row, const std::string& where,
    std::vector<std::string>& errors) {
  const std::optional<std::string_view> kind =
      row["kind"].value<std::string_view>();
  if (kind == kChangeableMobNormalKind) {
    return ChangeableMobKind::kNormal;
  }
  if (kind == kChangeableMobBossKind) {
    return ChangeableMobKind::kPartyQuestBoss;
  }
  if (kind == kChangeableMobEscortKind) {
    return ChangeableMobKind::kEscort;
  }
  errors.push_back(std::format("{}:{}: kind must be normal, boss or escort",
                               where, row.source().begin.line));
  return std::nullopt;
}

// A [[typed]] row's templates list. Listed templates need no changeableMob
void ReadChangeableMobTypedTemplates(
    const toml::table& row, const ChangeableMobTypedRate& rate,
    const std::string& where, std::vector<std::string>& errors,
    std::vector<ChangeableMobTypedRate>& by_template) {
  const toml::array* templates = row["templates"].as_array();
  if (templates == nullptr) {
    return;
  }
  for (const toml::node& node : *templates) {
    const std::optional<int64_t> id = node.value_exact<int64_t>();
    const wz::MobTemplate* mob =
        id && std::in_range<int32_t>(*id)
            ? wz::MobInfo::Get().GetMobTemplate(static_cast<int32_t>(*id))
            : nullptr;
    if (mob == nullptr) {
      errors.push_back(std::format("{}:{}: templates must be Mob.wz templates",
                                   where, row.source().begin.line));
      continue;
    }
    if (by_template.size() == kMaxChangeableMobTyped) {
      errors.push_back(std::format("{}: at most {} typed templates", where,
                                   kMaxChangeableMobTyped));
      return;
    }
    ChangeableMobTypedRate entry = rate;
    entry.type.clear();
    entry.template_id = mob->template_id();
    by_template.push_back(std::move(entry));
  }
}

// [[typed]] is optional: a file without it scales every template untyped
std::vector<ChangeableMobTypedRate> ReadChangeableMobTyped(
    const toml::table& root, const std::string& where,
    std::vector<std::string>& errors,
    std::vector<ChangeableMobTypedRate>& by_template) {
  std::vector<ChangeableMobTypedRate> typed;
  const toml::array* list = root[kChangeableMobTypedRows].as_array();
  if (list == nullptr) {
    return typed;
  }
  for (const toml::node& node : *list) {
    const toml::table* row = node.as_table();
    const toml::array* types =
        row != nullptr ? (*row)["types"].as_array() : nullptr;
    if (row == nullptr ||
        (types == nullptr && !(*row)["templates"].is_array())) {
      errors.push_back(std::format(
          "{}: a [[typed]] row needs a types or templates list", where));
      continue;
    }
    const std::optional<ChangeableMobKind> kind =
        ReadChangeableMobKind(*row, where, errors);
    const auto read = [&](const std::string_view field, const int64_t fallback,
                          const int64_t max) {
      if (!row->contains(field)) {
        return static_cast<int32_t>(fallback);
      }
      return static_cast<int32_t>(
          ReadChangeableMobInt(*row, field, 0, max, where, errors)
              .value_or(fallback));
    };
    ChangeableMobTypedRate rate;
    rate.kind = kind.value_or(ChangeableMobKind::kNormal);
    rate.hp = read("hp", util::kPercent, kMaxChangeableMobRate);
    rate.exp = read("exp", util::kPercent, kMaxChangeableMobRate);
    rate.attack = read("attack", util::kPercent, kMaxChangeableMobRate);
    rate.reference = read("reference", 0, std::numeric_limits<int32_t>::max());
    if (rate.reference != 0 &&
        wz::MobInfo::Get().GetMobTemplate(rate.reference) == nullptr) {
      errors.push_back(std::format("{}:{}: reference {} is not a mob", where,
                                   row->source().begin.line, rate.reference));
    }
    ReadChangeableMobTypedTemplates(*row, rate, where, errors, by_template);
    if (types == nullptr) {
      continue;
    }
    for (const toml::node& type : *types) {
      const std::optional<std::string_view> name =
          type.value<std::string_view>();
      if (!name || name->empty()) {
        errors.push_back(std::format("{}:{}: types must be strings", where,
                                     row->source().begin.line));
        continue;
      }
      if (typed.size() == kMaxChangeableMobTyped) {
        errors.push_back(std::format("{}: at most {} typed names", where,
                                     kMaxChangeableMobTyped));
        return typed;
      }
      rate.type = std::string(*name);
      typed.push_back(rate);
    }
  }
  std::ranges::sort(typed, {}, &ChangeableMobTypedRate::type);
  if (std::ranges::adjacent_find(typed, {}, &ChangeableMobTypedRate::type) !=
      typed.end()) {
    errors.push_back(
        std::format("{}: a changeableMob_Type is typed twice", where));
  }
  std::ranges::sort(by_template, {}, &ChangeableMobTypedRate::template_id);
  if (std::ranges::adjacent_find(by_template, {},
                                 &ChangeableMobTypedRate::template_id) !=
      by_template.end()) {
    errors.push_back(std::format("{}: a template is typed twice", where));
  }
  return typed;
}

int64_t ScaleByRatio(const int64_t value, const int64_t numerator,
                     const int64_t denominator) {
  if (denominator <= 0) {
    return value;
  }
  const double scaled = static_cast<double>(value) *
                        static_cast<double>(numerator) /
                        static_cast<double>(denominator);
  return static_cast<int64_t>(
      std::clamp(scaled, 0.0, static_cast<double>(kMaxChangeableMobHp)));
}

void ApplyTypedRate(const ChangeableMobTypedRate& rate,
                    const wz::MobTemplate& base, wz::MobScaledStats& stats) {
  const wz::MobTemplate* reference =
      rate.reference != 0 ? wz::MobInfo::Get().GetMobTemplate(rate.reference)
                          : nullptr;
  stats.max_hp =
      std::max<int64_t>(ScaleByRatio(stats.max_hp, rate.hp, util::kPercent), 1);
  int64_t exp = ScaleByRatio(stats.exp, rate.exp, util::kPercent);
  if (reference != nullptr) {
    stats.max_hp = std::max<int64_t>(
        ScaleByRatio(stats.max_hp, base.max_hp(), reference->max_hp()), 1);
    exp = ScaleByRatio(exp, base.exp(), reference->exp());
  }
  stats.max_hp = std::min(stats.max_hp, kMaxChangeableMobHp);
  stats.exp = util::ClampToInt32(exp);
  stats.pa_damage = util::ClampToInt32(int64_t{stats.pa_damage} * rate.attack /
                                       util::kPercent);
  stats.ma_damage = util::ClampToInt32(int64_t{stats.ma_damage} * rate.attack /
                                       util::kPercent);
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
  table.buffed_normal_ = ReadChangeableMobRows(
      root, kChangeableMobBuffedNormalRows, where, result.errors);
  table.buffed_boss_ = ReadChangeableMobRows(root, kChangeableMobBuffedBossRows,
                                             where, result.errors);
  table.typed_ = ReadChangeableMobTyped(root, where, result.errors,
                                        table.typed_templates_);
  if (result.errors.empty()) {
    result.row_count = table.normal_.size() + table.boss_.size() +
                       table.buffed_normal_.size() + table.buffed_boss_.size();
    MutableChangeableMobTable() = std::move(table);
  }
  return result;
}

const ChangeableMobTable& ChangeableMobTable::Get() {
  return MutableChangeableMobTable();
}

std::span<const ChangeableMobRow> ChangeableMobTable::rows(
    const ChangeableMobKind kind, const bool buffed_rows) const {
  switch (kind) {
    case ChangeableMobKind::kPartyQuestBoss:
      return buffed_rows ? buffed_boss_ : boss_;
    case ChangeableMobKind::kEscort:
      return normal_;
    case ChangeableMobKind::kNormal:
      break;
  }
  return buffed_rows ? buffed_normal_ : normal_;
}

const ChangeableMobTypedRate* ChangeableMobTable::FindTyped(
    const std::string_view type) const {
  const auto found =
      std::ranges::lower_bound(typed_, type, {}, &ChangeableMobTypedRate::type);
  return found != typed_.end() && found->type == type ? &*found : nullptr;
}

const ChangeableMobTypedRate* ChangeableMobTable::FindTypedTemplate(
    const int32_t template_id) const {
  const auto found = std::ranges::lower_bound(
      typed_templates_, template_id, {}, &ChangeableMobTypedRate::template_id);
  return found != typed_templates_.end() && found->template_id == template_id
             ? &*found
             : nullptr;
}

const ChangeableMobTypedRate* ChangeableMobTable::FindTyped(
    const wz::MobTemplate& mob_template) const {
  if (const ChangeableMobTypedRate* by_template =
          FindTypedTemplate(mob_template.template_id())) {
    return by_template;
  }
  return FindTyped(mob_template.changeable_mob_type());
}

const ChangeableMobRow* ChangeableMobTable::Find(const ChangeableMobKind kind,
                                                 const int32_t level,
                                                 const bool buffed_rows) const {
  const std::span<const ChangeableMobRow> list = rows(kind, buffed_rows);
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

std::shared_ptr<const wz::MobTemplate> ChangeableMobScaler::FindScaled(
    const int32_t template_id) const {
  const auto found =
      std::ranges::find(cache_, template_id, &wz::MobTemplate::template_id);
  return found == cache_.end() ? nullptr : *found;
}

ChangeableMobModifiers BuffedRowModifiers() {
  if (!server::GetServerSettings().buffed_channels_enabled) {
    return {};
  }
  return {.buffed_rows = true,
          .lowest_row_level = constants::kMinChangeableMobLevel};
}

std::shared_ptr<const wz::MobTemplate> ScaleChangeableMob(
    const wz::MobTemplate& base, const int32_t level,
    const ChangeableMobModifiers& modifiers,
    const bool ignore_changeable_flag) {
  const ChangeableMobTable& table = ChangeableMobTable::Get();
  if (!ignore_changeable_flag && base.changeable_mob() == 0 &&
      table.FindTypedTemplate(base.template_id()) == nullptr) {
    return nullptr;
  }
  const ChangeableMobTypedRate* typed = table.FindTyped(base);
  ChangeableMobKind kind = modifiers.use_boss_flag && base.boss() != 0
                               ? ChangeableMobKind::kPartyQuestBoss
                               : ChangeableMobKindOf(base);
  if (typed != nullptr) {
    kind = typed->kind;
  }
  // An escort in a buffed run keeps the plain rows and their level 100 floor
  const int32_t lowest_row_level =
      modifiers.buffed_rows && kind == ChangeableMobKind::kEscort
          ? constants::kPartyQuestLowestChangeableRowLevel
          : modifiers.lowest_row_level;
  const ChangeableMobRow* row = table.Find(
      kind, std::max(level, lowest_row_level), modifiers.buffed_rows);
  if (row == nullptr) {
    return nullptr;
  }
  wz::MobScaledStats stats = row->stats;
  stats.level = level;
  if (typed != nullptr) {
    ApplyTypedRate(*typed, base, stats);
  }
  stats.max_hp += stats.max_hp * modifiers.hp_rate / util::kPercent;
  const auto raise_attack = [&modifiers](const int32_t attack) {
    return util::ClampToInt32(attack + int64_t{attack} * modifiers.attack_rate /
                                           util::kPercent);
  };
  stats.pa_damage = raise_attack(stats.pa_damage);
  stats.ma_damage = raise_attack(stats.ma_damage);
  stats.pd_rate += modifiers.defense_rate;
  stats.md_rate += modifiers.defense_rate;
  return MakeOwnedMobTemplate(base.WithScaledStats(stats), {});
}

std::shared_ptr<const wz::MobTemplate> ChangeableMobScaler::Scale(
    const wz::MobTemplate& base) {
  if (auto cached = FindScaled(base.template_id())) {
    return cached;
  }
  std::shared_ptr<const wz::MobTemplate> scaled =
      ScaleChangeableMob(base, level_, modifiers_, false);
  if (scaled == nullptr) {
    return nullptr;
  }
  if (cache_.size() < kMaxChangeableMobTemplates) {
    cache_.push_back(scaled);
  }
  return scaled;
}

bool ChangeableMobScaler::SetFixedStats(const wz::MobTemplate& base,
                                        const wz::MobScaledStats& stats) {
  if (stats.max_hp < 1) {
    return false;
  }
  std::shared_ptr<const wz::MobTemplate> fixed =
      MakeOwnedMobTemplate(base.WithScaledStats(stats), {});
  const auto found = std::ranges::find(cache_, base.template_id(),
                                       &wz::MobTemplate::template_id);
  if (found != cache_.end()) {
    *found = std::move(fixed);
    return true;
  }
  if (cache_.size() >= kMaxChangeableMobTemplates) {
    return false;
  }
  cache_.push_back(std::move(fixed));
  return true;
}

}  // namespace lonems::game::mob
