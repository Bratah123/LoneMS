#include "wz/skill_info.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "wz/game_data.h"
#include "wz/skill_formula.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

#define LONEMS_SKILL_FIELD_KEY(name, accessor, key) \
  std::pair<std::string_view, SkillField>{key, SkillField::name},
constexpr std::array kSkillFieldKeys{
    LONEMS_SKILL_FIELDS(LONEMS_SKILL_FIELD_KEY)};
#undef LONEMS_SKILL_FIELD_KEY

static_assert(kSkillFieldKeys.size() == kSkillFieldCount);

constexpr std::array<std::string_view, 2> kVectorComponents{".x", ".y"};

std::optional<SkillField> FindField(std::string_view key) {
  for (const auto& [field_key, field] : kSkillFieldKeys) {
    if (field_key == key) {
      return field;
    }
  }
  return std::nullopt;
}

std::optional<int32_t> ParseId(std::string_view text) {
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

struct FieldSource {
  SkillField field;
  std::string key;
  int component;
};

class EntryBuilder {
 public:
  EntryBuilder(int32_t skill_id, std::set<std::string>& ignored,
               SkillInfoStats& stats)
      : skill_id_(skill_id), ignored_(ignored), stats_(stats) {}

  void Collect(WzProperty values) {
    for (const WzProperty value : values) {
      const std::string_view key = value.name();
      if (value.type() == WzNodeType::kVector) {
        for (int component = 0; component < 2; ++component) {
          std::string vector_key(key);
          vector_key += kVectorComponents[component];
          Add(vector_key, std::string(key), component);
        }
      } else {
        Add(std::string(key), std::string(key), -1);
      }
    }
  }

  [[nodiscard]] const std::vector<FieldSource>& fields() const {
    return fields_;
  }

  [[nodiscard]] int32_t Value(WzProperty values, const FieldSource& source,
                              int32_t level) const {
    const WzProperty value = values[source.key];
    if (!value) {
      return 0;
    }
    if (source.component >= 0) {
      const WzVector vector = value.GetVector();
      return source.component == 0 ? vector.x : vector.y;
    }
    const bool milli = source.field == SkillField::kTMilli;
    std::optional<double> number;
    if (value.type() == WzNodeType::kInt ||
        value.type() == WzNodeType::kDouble) {
      number = value.GetDouble();
    } else if (value.type() == WzNodeType::kString) {
      number = EvaluateSkillFormula(value.GetString(), level);
      if (!number) {
        if (level == 1 && stats_.formula_error_samples.size() < 8) {
          stats_.formula_error_samples.push_back(std::format(
              "{} {}=\"{}\"", skill_id_, source.key, value.GetString()));
        }
        ++stats_.formula_errors;
        return 0;
      }
    } else {
      return 0;
    }
    return milli ? static_cast<int32_t>(std::lround(*number * 1000))
                 : static_cast<int32_t>(*number);
  }

 private:
  void Add(const std::string& lookup_key, std::string key, int component) {
    const std::optional<SkillField> found = FindField(lookup_key);
    if (!found) {
      if (lookup_key != "maxLevel") {
        ignored_.insert(lookup_key);
      }
      return;
    }
    if (std::ranges::any_of(fields_, [&](const FieldSource& source) {
          return source.field == *found;
        })) {
      return;
    }
    fields_.push_back(
        {.field = *found, .key = std::move(key), .component = component});
  }

  int32_t skill_id_;
  std::set<std::string>& ignored_;
  SkillInfoStats& stats_;
  std::vector<FieldSource> fields_;
};

}  // namespace

SkillInfo SkillInfo::Load(const WzPackage& skill_wz) {
  SkillInfo info;
  std::set<std::string> ignored;
  std::vector<size_t> value_offsets;
  std::vector<std::pair<size_t, size_t>> requirement_ranges;
  for (const WzProperty image : skill_wz.root()) {
    for (const WzProperty skill : image["skill"]) {
      const std::optional<int32_t> skill_id = ParseId(skill.name());
      if (!skill_id) {
        continue;
      }
      SkillEntry entry;
      entry.skill_id_ = *skill_id;
      entry.master_level_ = skill.GetInt("masterLevel", 0);
      entry.invisible_ = skill.GetInt("invisible", 0) != 0;
      entry.passive_ = skill.GetInt("psd", 0) != 0;
      entry.hyper_ = skill.GetInt("hyper", 0);
      entry.skill_type_ = skill.GetInt("skillType", 0);
      entry.slots_.fill(kNoSkillFieldSlot);

      const size_t requirement_start = info.requirements_.size();
      for (const WzProperty requirement : skill["req"]) {
        if (const std::optional<int32_t> id = ParseId(requirement.name())) {
          info.requirements_.push_back(
              {.skill_id = *id, .level = requirement.GetInt(0)});
        }
      }
      requirement_ranges.emplace_back(
          requirement_start, info.requirements_.size() - requirement_start);

      EntryBuilder builder(*skill_id, ignored, info.stats_);
      const WzProperty common = skill["common"];
      std::vector<WzProperty> explicit_levels;
      for (const WzProperty level : skill["level"]) {
        const std::optional<int32_t> number = ParseId(level.name());
        if (!number || *number < 1) {
          continue;
        }
        if (static_cast<size_t>(*number) > explicit_levels.size()) {
          explicit_levels.resize(static_cast<size_t>(*number));
        }
        explicit_levels[static_cast<size_t>(*number) - 1] = level;
        builder.Collect(level);
      }
      builder.Collect(common);
      entry.combat_orders_ = skill.GetInt("combatOrders", 0) != 0;
      entry.max_level_ = std::max(common.GetInt("maxLevel", 0),
                                  static_cast<int32_t>(explicit_levels.size()));
      // Like the client, combatOrders formula skills keep 4 levels past max.
      entry.level_count_ =
          entry.max_level_ + (entry.combat_orders_ && common ? 4 : 0);

      const std::vector<FieldSource>& fields = builder.fields();
      if (fields.size() >= kNoSkillFieldSlot) {
        throw std::runtime_error(
            std::format("skill {} uses {} fields; slots hold at most {}",
                        *skill_id, fields.size(), kNoSkillFieldSlot - 1));
      }
      entry.stride_ = static_cast<uint8_t>(fields.size());
      for (size_t slot = 0; slot < fields.size(); ++slot) {
        entry.slots_[static_cast<size_t>(fields[slot].field)] =
            static_cast<uint8_t>(slot);
      }
      value_offsets.push_back(info.values_.size());
      for (int32_t level = 1; level <= entry.level_count_; ++level) {
        const WzProperty explicit_level =
            static_cast<size_t>(level) <= explicit_levels.size()
                ? explicit_levels[static_cast<size_t>(level) - 1]
                : WzProperty();
        for (const FieldSource& source : fields) {
          // An explicit level value wins unless it is 0; then the common
          // formula applies (client rule, see Section 6).
          int32_t value = builder.Value(explicit_level, source, level);
          if (value == 0 && common) {
            value = builder.Value(common, source, level);
          }
          info.values_.push_back(value);
        }
      }
      info.stats_.levels += static_cast<size_t>(entry.level_count_);
      info.entries_.push_back(entry);
    }
  }

  for (size_t i = 0; i < info.entries_.size(); ++i) {
    SkillEntry& entry = info.entries_[i];
    entry.values_ = info.values_.data() + value_offsets[i];
    entry.requirements_ =
        std::span(info.requirements_)
            .subspan(requirement_ranges[i].first, requirement_ranges[i].second);
  }
  std::ranges::sort(info.entries_, {}, &SkillEntry::skill_id_);
  info.stats_.skills = info.entries_.size();
  info.stats_.values = info.values_.size();
  info.stats_.ignored_keys = ignored.size();
  info.LoadMobSkill(skill_wz.root()["MobSkill.img"]);
  return info;
}

void SkillInfo::LoadMobSkill(WzProperty mob_skill_img) {
  std::vector<std::pair<size_t, size_t>> level_ranges;
  std::vector<std::pair<size_t, size_t>> summon_ranges;
  for (const WzProperty skill : mob_skill_img) {
    const std::optional<int32_t> skill_id = ParseId(skill.name());
    if (!skill_id) {
      continue;
    }
    std::vector<WzProperty> levels;
    for (const WzProperty level : skill["level"]) {
      const std::optional<int32_t> number = ParseId(level.name());
      if (!number || *number < 1) {
        continue;
      }
      if (static_cast<size_t>(*number) > levels.size()) {
        levels.resize(static_cast<size_t>(*number));
      }
      levels[static_cast<size_t>(*number) - 1] = level;
    }
    level_ranges.emplace_back(mob_skill_levels_.size(), levels.size());
    for (const WzProperty level : levels) {
      MobSkillLevelData data;
#define LONEMS_MOB_SKILL_LOAD(accessor, key) \
  data.accessor = level.GetInt(key, 0);
      LONEMS_MOB_SKILL_LEVEL_INTS(LONEMS_MOB_SKILL_LOAD)
#undef LONEMS_MOB_SKILL_LOAD
#define LONEMS_MOB_SKILL_LOAD(accessor, key) \
  data.accessor = level[key].GetString();
      LONEMS_MOB_SKILL_LEVEL_STRINGS(LONEMS_MOB_SKILL_LOAD)
#undef LONEMS_MOB_SKILL_LOAD
      data.lt = level["lt"].GetVector();
      data.rb = level["rb"].GetVector();
      data.property = level;
      const size_t summon_start = mob_skill_summons_.size();
      for (const WzProperty summon : level) {
        if (summon.type() == WzNodeType::kInt && ParseId(summon.name())) {
          mob_skill_summons_.push_back(summon.GetInt(0));
        }
      }
      summon_ranges.emplace_back(summon_start,
                                 mob_skill_summons_.size() - summon_start);
      mob_skill_levels_.push_back(data);
    }
    MobSkillEntry entry;
    entry.skill_id_ = *skill_id;
    mob_skills_.push_back(entry);
  }
  for (size_t i = 0; i < mob_skill_levels_.size(); ++i) {
    mob_skill_levels_[i].summons =
        std::span(mob_skill_summons_)
            .subspan(summon_ranges[i].first, summon_ranges[i].second);
  }
  for (size_t i = 0; i < mob_skills_.size(); ++i) {
    mob_skills_[i].levels_ =
        std::span(mob_skill_levels_)
            .subspan(level_ranges[i].first, level_ranges[i].second);
  }
  std::ranges::sort(mob_skills_, {}, &MobSkillEntry::skill_id_);
}

const MobSkillLevelData* MobSkillEntry::GetLevelData(int32_t level) const {
  return level >= 1 && static_cast<size_t>(level) <= levels_.size()
             ? &levels_[static_cast<size_t>(level) - 1]
             : nullptr;
}

const MobSkillEntry* SkillInfo::GetMobSkill(int32_t skill_id) const {
  const auto found = std::ranges::lower_bound(mob_skills_, skill_id, {},
                                              &MobSkillEntry::skill_id_);
  return found != mob_skills_.end() && found->skill_id_ == skill_id ? &*found
                                                                    : nullptr;
}

const MobSkillLevelData* SkillInfo::GetMobSkillLevelData(int32_t skill_id,
                                                         int32_t level) const {
  const MobSkillEntry* entry = GetMobSkill(skill_id);
  return entry != nullptr ? entry->GetLevelData(level) : nullptr;
}

const SkillEntry* SkillInfo::GetSkill(int32_t skill_id) const {
  const auto found =
      std::ranges::lower_bound(entries_, skill_id, {}, &SkillEntry::skill_id_);
  return found != entries_.end() && found->skill_id_ == skill_id ? &*found
                                                                 : nullptr;
}

const SkillInfo& SkillInfo::Get() { return GameData::Get().skill_info(); }

}  // namespace lonems::wz
