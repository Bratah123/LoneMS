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
static_assert(kSkillFieldCount < kNoSkillFieldSlot);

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
      std::vector<WzProperty> level_values;
      if (const WzProperty common = skill["common"]) {
        entry.max_level_ = std::max(common.GetInt("maxLevel", 0), 0);
        builder.Collect(common);
        level_values.assign(static_cast<size_t>(entry.max_level_), common);
      } else if (const WzProperty levels = skill["level"]) {
        for (const WzProperty level : levels) {
          const std::optional<int32_t> number = ParseId(level.name());
          if (!number || *number < 1) {
            continue;
          }
          if (static_cast<size_t>(*number) > level_values.size()) {
            level_values.resize(static_cast<size_t>(*number));
          }
          level_values[static_cast<size_t>(*number) - 1] = level;
          builder.Collect(level);
        }
        entry.max_level_ = static_cast<int32_t>(level_values.size());
      }

      const std::vector<FieldSource>& fields = builder.fields();
      entry.stride_ = static_cast<uint8_t>(fields.size());
      for (size_t slot = 0; slot < fields.size(); ++slot) {
        entry.slots_[static_cast<size_t>(fields[slot].field)] =
            static_cast<uint8_t>(slot);
      }
      value_offsets.push_back(info.values_.size());
      for (int32_t level = 1; level <= entry.max_level_; ++level) {
        const WzProperty values = level_values[static_cast<size_t>(level) - 1];
        for (const FieldSource& source : fields) {
          info.values_.push_back(builder.Value(values, source, level));
        }
      }
      info.stats_.levels += static_cast<size_t>(entry.max_level_);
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
  return info;
}

const SkillEntry* SkillInfo::GetSkill(int32_t skill_id) const {
  const auto found =
      std::ranges::lower_bound(entries_, skill_id, {}, &SkillEntry::skill_id_);
  return found != entries_.end() && found->skill_id_ == skill_id ? &*found
                                                                 : nullptr;
}

const SkillInfo& SkillInfo::Get() { return GameData::Get().skill_info(); }

}  // namespace lonems::wz
