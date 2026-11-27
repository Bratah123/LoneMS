#include "wz/skill_info.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "util/find.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/skill_formula.h"
#include "wz/wz_package.h"

namespace lonems::wz {

constexpr int32_t kMaxCancleTypeBit = 7;

uint16_t ParseCancleTypeMask(const WzProperty dir) {
  uint16_t mask = 0;
  for (const WzProperty entry : dir) {
    const int32_t bit = entry.GetInt(-1);
    if (bit >= 0 && bit <= kMaxCancleTypeBit) {
      mask = static_cast<uint16_t>(mask | (1U << bit));
    }
  }
  return mask;
}

namespace {

#define LONEMS_SKILL_FIELD_KEY(name, accessor, key) \
  std::pair<std::string_view, SkillField>{key, SkillField::name},
constexpr auto kSkillFieldKeys = [] {
  std::array<std::pair<std::string_view, SkillField>, kSkillFieldCount> keys{
      {LONEMS_SKILL_FIELDS(LONEMS_SKILL_FIELD_KEY)}};
  std::ranges::sort(keys, {}, &std::pair<std::string_view, SkillField>::first);
  return keys;
}();
#undef LONEMS_SKILL_FIELD_KEY

static_assert(kSkillFieldKeys.size() == kSkillFieldCount);

constexpr std::array<std::string_view, 2> kVectorComponents{".x", ".y"};

std::optional<SkillField> FindField(const std::string_view key) {
  const auto* found = util::FindSorted(
      kSkillFieldKeys, key, &std::pair<std::string_view, SkillField>::first);
  return found != nullptr ? std::optional<SkillField>(found->second)
                          : std::nullopt;
}

// get_element_attribute 0xC69070 on the first elemAttr letter
int32_t ParseSkillElement(const std::string_view text) {
  if (text.empty()) {
    return 0;
  }
  switch (text.front()) {
    case 'I':
    case 'i':
      return 1;
    case 'F':
    case 'f':
      return 2;
    case 'L':
    case 'l':
      return 3;
    case 'S':
    case 's':
      return 4;
    case 'H':
    case 'h':
      return 5;
    case 'D':
    case 'd':
      return 6;
    case 'U':
    case 'u':
      return 7;
    case 'G':
    case 'g':
      return 8;
    default:
      return 0;
  }
}

// Each numeric child of psdSkill or psdWT, as (offset, count) into out
std::pair<size_t, size_t> LoadAdditionPsd(const WzProperty list,
                                          std::vector<AdditionPsdOffset>& out) {
  const size_t start = out.size();
  for (const WzProperty child : list) {
    const std::optional<int32_t> key = util::ParseInt32(child.name());
    if (!key) {
      continue;
    }
    AdditionPsdOffset offset{.key = *key};
#define LONEMS_ADDITION_PSD_READ(name, wz_key) \
  offset.name = child.GetInt(wz_key, 0);
    LONEMS_ADDITION_PSD_FIELDS(LONEMS_ADDITION_PSD_READ)
#undef LONEMS_ADDITION_PSD_READ
    out.push_back(offset);
  }
  return {start, out.size() - start};
}

// TargetMob child names as a sorted set (0xCD26DC), (offset, count) into out
std::pair<size_t, size_t> LoadTargetMobs(const WzProperty list,
                                         std::vector<int32_t>& out) {
  const size_t start = out.size();
  for (const WzProperty child : list) {
    if (const std::optional<int32_t> id = util::ParseInt32(child.name())) {
      out.push_back(*id);
    }
  }
  const std::ptrdiff_t first = static_cast<std::ptrdiff_t>(start);
  std::sort(out.begin() + first, out.end());
  out.erase(std::unique(out.begin() + first, out.end()), out.end());
  return {start, out.size() - start};
}

// LoadExceedInfo 0xCA7A50 fetches list/0, list/1, ... below the child count
void LoadExceedSteps(const WzProperty exceed_info, const int32_t parent,
                     std::vector<ExceedStep>& out) {
  // 0xCA7DC7: a missing next reads -1, then takes the default
  constexpr int32_t kNoNext = -1;
  // 0xCA7E40: the default next stops two below the child count
  constexpr int32_t kNextCountMargin = 2;
  const WzProperty list = exceed_info["list"];
  const auto count = static_cast<int32_t>(list.child_count());
  const int32_t default_time =
      list.GetInt("defaultTime", exceed_info.GetInt("defaultTime", 0));
  const size_t start = out.size();
  for (int32_t index = 0; index < count; ++index) {
    const WzProperty entry = list[std::to_string(index)];
    if (!entry.valid()) {
      break;
    }
    ExceedStep step{.parent = parent,
                    .skill = index == 0 ? parent : entry.GetInt("skill", 0),
                    .time = entry.GetInt("time", 0),
                    .next = entry.GetInt("next", kNoNext)};
    if (step.next == kNoNext) {
      step.next = std::min(index + 1, count - kNextCountMargin);
    }
    if (step.time <= 0) {
      step.time = default_time;
    }
    if (step.skill <= 0 || step.time <= 0) {
      out.resize(start);
      return;
    }
    out.push_back(step);
  }
}

// The keys CSkillInfo::LoadSkill 0xCCA072 reads after weapon
constexpr std::array<std::string_view, 8> kExtraWeaponKeys = {
    "weapon2", "weapon3", "weapon4", "weapon5",
    "weapon6", "weapon7", "weapon8", "weapon9"};

// weapon if positive, then weapon2 on until the first one not positive
std::pair<size_t, size_t> LoadWeapons(const WzProperty skill,
                                      std::vector<int32_t>& out) {
  const size_t start = out.size();
  if (const int32_t weapon = skill.GetInt("weapon", 0); weapon > 0) {
    out.push_back(weapon);
  }
  for (const std::string_view key : kExtraWeaponKeys) {
    const int32_t weapon = skill.GetInt(key, 0);
    if (weapon <= 0) {
      break;
    }
    out.push_back(weapon);
  }
  return {start, out.size() - start};
}

// Skill.wz's longest skillPlus list is 9, after addAttack/skill
constexpr size_t kMaxAddAttackSkills = 10;

// CAddAttackAfterSkill::SetAddSkill 0x4A7470 picks among these candidates
std::pair<size_t, size_t> LoadAddAttackSkills(const WzProperty add_attack,
                                              std::vector<int32_t>& out) {
  const size_t start = out.size();
  if (const int32_t first = add_attack.GetInt("skill", 0); first > 0) {
    out.push_back(first);
  }
  for (const WzProperty plus : add_attack["skillPlus"]) {
    if (out.size() - start >= kMaxAddAttackSkills) {
      break;
    }
    if (const int32_t id = plus.GetInt(0); id > 0) {
      out.push_back(id);
    }
  }
  return {start, out.size() - start};
}

constexpr std::array<std::string_view, 6> kNonStatSkillKeys = {
    "action", "ball", "hit", "hs", "maxLevel", "mob"};

struct FieldSource {
  SkillField field;
  std::string_view key;
  int component = -1;
  WzProperty common_value;
};

class EntryBuilder {
 public:
  EntryBuilder(const int32_t skill_id, std::set<std::string>& ignored,
               SkillInfoStats& stats)
      : skill_id_(skill_id), ignored_(ignored), stats_(stats) {}

  void Collect(WzProperty values, const bool is_common = false) {
    for (const WzProperty value : values) {
      const std::string_view key = value.name();
      if (value.type() == WzNodeType::kVector) {
        for (int component = 0; component < 2; ++component) {
          const std::string_view suffix = kVectorComponents[component];
          if (key.size() + suffix.size() <= 64) {
            std::array<char, 64> buffer{};
            std::ranges::copy(key, buffer.begin());
            std::ranges::copy(
                suffix,
                buffer.begin() + static_cast<std::ptrdiff_t>(key.size()));
            Add({buffer.data(), key.size() + suffix.size()}, key, component,
                is_common ? value : WzProperty{});
          } else {
            std::string vector_key(key);
            vector_key += suffix;
            Add(vector_key, key, component, is_common ? value : WzProperty{});
          }
        }
      } else {
        Add(key, key, -1, is_common ? value : WzProperty{});
      }
    }
  }

  [[nodiscard]] const std::vector<FieldSource>& fields() const {
    return fields_;
  }

  [[nodiscard]] int32_t EvalValue(const WzProperty value,
                                  const FieldSource& source,
                                  const int32_t level) const {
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

  [[nodiscard]] int32_t Value(WzProperty values, const FieldSource& source,
                              const int32_t level) const {
    return EvalValue(values[source.key], source, level);
  }

 private:
  void Add(const std::string_view lookup_key, const std::string_view key,
           const int component, const WzProperty common_value) {
    const std::optional<SkillField> found = FindField(lookup_key);
    if (!found) {
      if (!std::ranges::contains(kNonStatSkillKeys, lookup_key)) {
        ignored_.emplace(lookup_key);
      }
      return;
    }
    for (FieldSource& source : fields_) {
      if (source.field == *found) {
        if (common_value && !source.common_value) {
          source.common_value = common_value;
        }
        return;
      }
    }
    fields_.push_back({.field = *found,
                       .key = key,
                       .component = component,
                       .common_value = common_value});
  }

  int32_t skill_id_;
  std::set<std::string>& ignored_;
  SkillInfoStats& stats_;
  std::vector<FieldSource> fields_;
};

constexpr int32_t kMobSkillScreenDefaultFrameDelayMs = 120;

int32_t GetMobSkillScreenDurationMs(const WzProperty screen) {
  int64_t duration_ms = 0;
  for (const WzProperty child : screen) {
    const WzProperty frame = child.ResolveUol();
    if (frame.valid() && frame.type() == WzNodeType::kCanvas) {
      duration_ms += std::max(
          frame.GetInt("delay", kMobSkillScreenDefaultFrameDelayMs), 0);
    }
  }
  return static_cast<int32_t>(
      std::min<int64_t>(duration_ms, std::numeric_limits<int32_t>::max()));
}

using MobSummonGroupRanges =
    std::array<std::pair<size_t, size_t>, kMaxMobSummonGroups>;

size_t CollectMobSummonGroups(const WzProperty mob_group,
                              const int32_t skill_id, const size_t level,
                              std::vector<int32_t>& summons,
                              MobSummonGroupRanges& ranges) {
  size_t count = 0;
  for (size_t group = 0;; ++group) {
    const WzProperty members = mob_group[std::to_string(group)];
    if (!members.valid()) {
      break;
    }
    if (count == ranges.size()) {
      util::LogWarn(
          "[WZ] MobSkill {} level {} has more than {} mobGroup groups, the "
          "rest are ignored",
          skill_id, level, ranges.size());
      break;
    }
    const size_t start = summons.size();
    for (size_t member = 0;; ++member) {
      const WzProperty template_id = members[std::to_string(member)];
      if (!template_id.valid()) {
        break;
      }
      if (member == kMaxMobSummonGroupMembers) {
        util::LogWarn(
            "[WZ] MobSkill {} level {} mobGroup {} has more than {} mobs, "
            "the rest are ignored",
            skill_id, level, group, kMaxMobSummonGroupMembers);
        break;
      }
      if (const int32_t id = template_id.GetInt(0); id > 0) {
        summons.push_back(id);
      }
    }
    if (summons.size() > start) {
      ranges[count++] = {start, summons.size() - start};
    }
  }
  return count;
}

}  // namespace

SkillInfo SkillInfo::Load(const WzPackage& skill_wz) {
  SkillInfo info;
  std::set<std::string> ignored;
  std::vector<size_t> value_offsets;
  std::vector<std::pair<size_t, size_t>> requirement_ranges;
  std::vector<std::pair<size_t, size_t>> final_attack_ranges;
  std::vector<std::pair<size_t, size_t>> weapon_ranges;
  std::vector<std::pair<size_t, size_t>> psd_ranges;
  std::vector<std::pair<size_t, size_t>> weapon_psd_ranges;
  std::vector<std::pair<size_t, size_t>> target_mob_ranges;
  std::vector<std::pair<size_t, size_t>> skill_weapon_ranges;
  std::vector<std::pair<size_t, size_t>> add_attack_ranges;
  for (const WzProperty image : skill_wz.root()) {
    for (const WzProperty skill : image["skill"]) {
      const std::optional<int32_t> skill_id = util::ParseInt32(skill.name());
      if (!skill_id) {
        continue;
      }
      SkillEntry entry;
      entry.skill_id_ = *skill_id;
      entry.master_level_ = skill.GetInt("masterLevel", 0);
      entry.invisible_ = skill.GetInt("invisible", 0) != 0;
      entry.has_effect_ = skill["effect"].valid();
      entry.has_move_effect_ = skill["moveEffect"].valid();
      entry.psd_ = skill.GetInt("psd", 0);
      entry.hyper_ = skill.GetInt("hyper", 0);
      entry.skill_type_ = skill.GetInt("skillType", 0);
      const WzProperty skill_info = skill["info"];
      const WzProperty skill_info2 = skill["info2"];
      const WzProperty growth_info = skill["growthInfo"];
      const WzProperty exceed_info = skill["exceedInfo"];
      const WzProperty add_attack = skill["addAttack"];
      entry.info_type_ = skill_info.GetInt("type", 0);
      entry.element_ = ParseSkillElement(skill["elemAttr"].GetString());
      entry.req_level_ = skill.GetInt("reqLev", 0);
      entry.disable_ = skill.GetInt("disable", 0) != 0;
      entry.fix_level_ = skill.GetInt("fixLevel", 0);
      entry.set_item_reason_ = skill.GetInt("setItemReason", 0);
      entry.set_item_parts_count_ = skill.GetInt("setItemPartsCount", 0);
      entry.normal_gauge_ = skill.GetInt("normalGauge", 0);
      entry.command_gauge_ = skill.GetInt("commandGauge", 0);
      entry.pet_passive_ = skill.GetInt("petPassive", 0) != 0;
      entry.not_removed_by_dispel_ = skill.GetInt("notRemoved", 0) != 0;
      entry.ignore_counter_ = skill_info2.GetInt("ignoreCounter", 0) != 0;
      entry.mes_to_boss_ = skill_info2.GetInt("mesToBoss", 0) != 0;
      entry.deadly_attack_ = skill_info.GetInt("deadlyAttack", 0) != 0;
      entry.is_forbidden_ = skill.GetInt("isForbidden", 0) != 0;
      entry.cancle_type_mask_ = ParseCancleTypeMask(skill["cancleType"]);
      entry.periodic_attack_count_ =
          skill_info.GetInt("periodicAttackCount", 0);
      entry.growth_info_ = growth_info.valid();
      entry.growth_level_quest_ =
          static_cast<uint16_t>(growth_info.GetInt("questRecordID_Level", 0));
      // CSkillInfo::LoadExceedInfo 0xCA7A50: entry 0 is the skill itself
      for (const WzProperty exceed : exceed_info["list"]) {
        const int32_t exceed_skill = exceed.GetInt("skill", 0);
        if (exceed_skill > 0 && exceed_skill != *skill_id) {
          info.exceed_parents_.emplace_back(exceed_skill, *skill_id);
        }
      }
      LoadExceedSteps(exceed_info, *skill_id, info.exceed_steps_);
      entry.mob_code_ = skill.GetInt("mobCode", 0);
      entry.vehicle_id_ = skill.GetInt("vehicleID", 0);
      entry.quarter_view_riding_ = skill.GetInt("quarterViewRiding", 0) != 0;
      entry.quarter_view_action_ = skill.GetInt("quarterViewAction", 0) != 0;
      entry.taming_mob_ = skill.GetInt("skillTamingMob", 0);
      entry.slots_.fill(kNoSkillFieldSlot);
      target_mob_ranges.push_back(
          LoadTargetMobs(skill["TargetMob"], info.target_mobs_));
      skill_weapon_ranges.push_back(LoadWeapons(skill, info.weapons_));
      entry.sub_weapon_ = skill.GetInt("subWeapon", 0);
      entry.add_attack_skill_ = add_attack.GetInt("skill", 0);
      entry.add_attack_type_ = add_attack.GetInt("type", 0);
      entry.add_attack_is_auto_ = add_attack.GetInt("isAuto", 0) != 0;
      entry.add_attack_permit_time_ = add_attack.GetInt("permitTime", 0);
      add_attack_ranges.push_back(
          LoadAddAttackSkills(add_attack, info.add_attack_skills_));
      entry.zero_category_index_ = skill.GetInt("categoryIndex", 0);

      const WzProperty req = skill["req"];
      entry.req_user_level_ = ReqUserLevel{
          .level = req.GetInt("level", 0),
          .next_level = static_cast<float>(req["nextLevel"].GetDouble(0.0)),
          .req_amount = req.GetInt("reqAmount", 0),
          .req_tier_point = req.GetInt("reqTierPoint", 0)};
      const size_t requirement_start = info.requirements_.size();
      for (const WzProperty requirement : req) {
        if (const std::optional<int32_t> id =
                util::ParseInt32(requirement.name())) {
          info.requirements_.push_back(
              {.skill_id = *id, .level = requirement.GetInt(0)});
        }
      }
      requirement_ranges.emplace_back(
          requirement_start, info.requirements_.size() - requirement_start);
      psd_ranges.push_back(
          LoadAdditionPsd(skill["psdSkill"], info.addition_psds_));
      weapon_psd_ranges.push_back(
          LoadAdditionPsd(skill["psdWT"], info.addition_psds_));

      const size_t final_attack_start = info.final_attacks_.size();
      for (const WzProperty final_attack : skill["finalAttack"]) {
        const std::optional<int32_t> id = util::ParseInt32(final_attack.name());
        if (!id) {
          continue;
        }
        const size_t weapon_start = info.final_attack_weapon_types_.size();
        for (const WzProperty weapon : final_attack) {
          if (util::ParseInt32(weapon.name())) {
            info.final_attack_weapon_types_.push_back(weapon.GetInt(0));
          }
        }
        weapon_ranges.emplace_back(
            weapon_start,
            info.final_attack_weapon_types_.size() - weapon_start);
        // notOnlyOnAttackSuccess 1 clears it, an absent key keeps it set
        const int32_t not_only_on_attack =
            final_attack.GetInt("notOnlyOnAttackSuccess", -1);
        info.final_attacks_.push_back(
            FinalAttack{.skill_id = *id,
                        .delay = final_attack.GetInt("delay", -1),
                        .only_on_attack =
                            not_only_on_attack == -1 || not_only_on_attack == 0,
                        .weapon_types = {}});
        info.final_attack_skills_.push_back(*id);
      }
      final_attack_ranges.emplace_back(
          final_attack_start, info.final_attacks_.size() - final_attack_start);

      EntryBuilder builder(*skill_id, ignored, info.stats_);
      const WzProperty common = skill["common"];
      std::vector<WzProperty> explicit_levels;
      for (const WzProperty level : skill["level"]) {
        const std::optional<int32_t> number = util::ParseInt32(level.name());
        if (!number || *number < 1) {
          continue;
        }
        if (static_cast<size_t>(*number) > explicit_levels.size()) {
          explicit_levels.resize(static_cast<size_t>(*number));
        }
        explicit_levels[static_cast<size_t>(*number) - 1] = level;
        builder.Collect(level);
      }
      builder.Collect(common, true);
      entry.combat_orders_ = skill.GetInt("combatOrders", 0) != 0;
      entry.max_level_ = std::max(common.GetInt("maxLevel", 0),
                                  static_cast<int32_t>(explicit_levels.size()));
      // Like the client, combatOrders formula skills keep 4 levels past max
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
        entry.slots_[std::to_underlying(fields[slot].field)] =
            static_cast<uint8_t>(slot);
      }
      value_offsets.push_back(info.values_.size());
      for (int32_t level = 1; level <= entry.level_count_; ++level) {
        const WzProperty explicit_level =
            static_cast<size_t>(level) <= explicit_levels.size()
                ? explicit_levels[static_cast<size_t>(level) - 1]
                : WzProperty();
        for (const FieldSource& source : fields) {
          // A nonzero explicit level value overrides the common formula
          int32_t value =
              explicit_level ? builder.Value(explicit_level, source, level) : 0;
          if (value == 0 && source.common_value) {
            value = builder.EvalValue(source.common_value, source, level);
          }
          info.values_.push_back(value);
        }
      }
      info.stats_.levels += static_cast<size_t>(entry.level_count_);
      info.entries_.push_back(entry);
    }
  }

  info.final_attacks_.shrink_to_fit();
  info.final_attack_weapon_types_.shrink_to_fit();
  for (size_t i = 0; i < info.final_attacks_.size(); ++i) {
    info.final_attacks_[i].weapon_types =
        std::span(info.final_attack_weapon_types_)
            .subspan(weapon_ranges[i].first, weapon_ranges[i].second);
  }
  info.addition_psds_.shrink_to_fit();
  info.target_mobs_.shrink_to_fit();
  info.weapons_.shrink_to_fit();
  info.add_attack_skills_.shrink_to_fit();
  for (size_t i = 0; i < info.entries_.size(); ++i) {
    SkillEntry& entry = info.entries_[i];
    entry.values_ = info.values_.data() + value_offsets[i];
    entry.target_mobs_ =
        std::span(info.target_mobs_)
            .subspan(target_mob_ranges[i].first, target_mob_ranges[i].second);
    entry.weapons_ = std::span(info.weapons_)
                         .subspan(skill_weapon_ranges[i].first,
                                  skill_weapon_ranges[i].second);
    entry.add_attack_skills_ =
        std::span(info.add_attack_skills_)
            .subspan(add_attack_ranges[i].first, add_attack_ranges[i].second);
    entry.addition_psd_ =
        std::span(info.addition_psds_)
            .subspan(psd_ranges[i].first, psd_ranges[i].second);
    entry.addition_weapon_psd_ =
        std::span(info.addition_psds_)
            .subspan(weapon_psd_ranges[i].first, weapon_psd_ranges[i].second);
    entry.requirements_ =
        std::span(info.requirements_)
            .subspan(requirement_ranges[i].first, requirement_ranges[i].second);
    entry.final_attacks_ = std::span(info.final_attacks_)
                               .subspan(final_attack_ranges[i].first,
                                        final_attack_ranges[i].second);
  }
  std::ranges::sort(info.final_attack_skills_);
  const auto [first, last] = std::ranges::unique(info.final_attack_skills_);
  info.final_attack_skills_.erase(first, last);
  info.final_attack_skills_.shrink_to_fit();
  std::ranges::sort(info.exceed_parents_);
  info.exceed_parents_.shrink_to_fit();
  std::ranges::stable_sort(info.exceed_steps_, {}, &ExceedStep::parent);
  info.exceed_steps_.shrink_to_fit();
  std::ranges::sort(info.entries_, {}, &SkillEntry::skill_id_);
  info.skill_index_.Build(info.entries_, &SkillEntry::skill_id_);
  info.stats_.skills = info.entries_.size();
  info.stats_.values = info.values_.size();
  info.stats_.ignored_keys = ignored.size();
  info.LoadMobSkill(skill_wz.root()["MobSkill.img"]);
  return info;
}

void SkillInfo::LoadMobSkill(WzProperty mob_skill_img) {
  std::vector<std::pair<size_t, size_t>> level_ranges;
  std::vector<std::pair<size_t, size_t>> summon_ranges;
  std::vector<std::pair<size_t, size_t>> add_dam_ranges;
  std::vector<MobSummonGroupRanges> summon_group_ranges;
  for (const WzProperty skill : mob_skill_img) {
    const std::optional<int32_t> skill_id = util::ParseInt32(skill.name());
    if (!skill_id) {
      continue;
    }
    std::vector<WzProperty> levels;
    for (const WzProperty level : skill["level"]) {
      const std::optional<int32_t> number = util::ParseInt32(level.name());
      if (!number || *number < 1) {
        continue;
      }
      if (static_cast<size_t>(*number) > levels.size()) {
        levels.resize(static_cast<size_t>(*number));
      }
      levels[static_cast<size_t>(*number) - 1] = level;
    }
    level_ranges.emplace_back(mob_skill_levels_.size(), levels.size());
    for (size_t level_index = 0; level_index < levels.size(); ++level_index) {
      const WzProperty level = levels[level_index];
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
      const WzProperty bomb_info = level["bombInfo"];
      data.bomb_lt = bomb_info["lt"].GetVector();
      data.bomb_rb = bomb_info["rb"].GetVector();
      data.bomb_time = bomb_info.GetInt("time", 0);
      data.screen_duration_ms =
          GetMobSkillScreenDurationMs(level["screen"].ResolveUol());
      data.property = level;
      const size_t summon_start = mob_skill_summons_.size();
      for (const WzProperty summon : level) {
        if (summon.type() == WzNodeType::kInt &&
            util::ParseInt32(summon.name())) {
          mob_skill_summons_.push_back(summon.GetInt(0));
        }
      }
      summon_ranges.emplace_back(summon_start,
                                 mob_skill_summons_.size() - summon_start);
      MobSummonGroupRanges groups{};
      data.summon_group_count =
          CollectMobSummonGroups(level["mobGroup"], *skill_id, level_index + 1,
                                 mob_skill_summons_, groups);
      summon_group_ranges.push_back(groups);
      if (data.summon_group_count > 1) {
        util::LogWarn(
            "[WZ] MobSkill {} level {} has {} mobGroup groups, the cast "
            "cycles through them in order (not traced in the client)",
            *skill_id, level_index + 1, data.summon_group_count);
      }
      if (data.summon_group_count > 0 && summon_ranges.back().second > 0) {
        util::LogWarn(
            "[WZ] MobSkill {} level {} has both a summon list and mobGroup, "
            "only mobGroup is cast",
            *skill_id, level_index + 1);
      }
      const size_t add_dam_start = mob_skill_add_dams_.size();
      for (const WzProperty add_dam : level["addDam"]) {
        mob_skill_add_dams_.push_back(add_dam.GetInt(0));
      }
      add_dam_ranges.emplace_back(add_dam_start,
                                  mob_skill_add_dams_.size() - add_dam_start);
      mob_skill_levels_.push_back(data);
    }
    MobSkillEntry entry;
    entry.skill_id_ = *skill_id;
    mob_skills_.push_back(entry);
  }
  mob_skill_add_dams_.shrink_to_fit();
  for (size_t i = 0; i < mob_skill_levels_.size(); ++i) {
    mob_skill_levels_[i].summons =
        std::span(mob_skill_summons_)
            .subspan(summon_ranges[i].first, summon_ranges[i].second);
    mob_skill_levels_[i].add_dam =
        std::span(mob_skill_add_dams_)
            .subspan(add_dam_ranges[i].first, add_dam_ranges[i].second);
    for (size_t group = 0; group < mob_skill_levels_[i].summon_group_count;
         ++group) {
      mob_skill_levels_[i].summon_groups[group] =
          std::span(mob_skill_summons_)
              .subspan(summon_group_ranges[i][group].first,
                       summon_group_ranges[i][group].second);
    }
  }
  for (size_t i = 0; i < mob_skills_.size(); ++i) {
    mob_skills_[i].levels_ =
        std::span(mob_skill_levels_)
            .subspan(level_ranges[i].first, level_ranges[i].second);
  }
  std::ranges::sort(mob_skills_, {}, &MobSkillEntry::skill_id_);
}

const MobSkillLevelData* MobSkillEntry::GetLevelData(
    const int32_t level) const {
  return level >= 1 && static_cast<size_t>(level) <= levels_.size()
             ? &levels_[static_cast<size_t>(level) - 1]
             : nullptr;
}

const MobSkillEntry* SkillInfo::GetMobSkill(const int32_t skill_id) const {
  return util::FindSorted(mob_skills_, skill_id, &MobSkillEntry::skill_id_);
}

const MobSkillLevelData* SkillInfo::GetMobSkillLevelData(
    const int32_t skill_id, const int32_t level) const {
  const MobSkillEntry* entry = GetMobSkill(skill_id);
  return entry != nullptr ? entry->GetLevelData(level) : nullptr;
}

// MobSkill.img marks a region placeholder level with nothing but this note
constexpr std::string_view kMobSkillRegionNoteKey = "info";

MobSkillLevelSupply SkillInfo::SupplyMobSkillLevel(
    const int32_t skill_id, const int32_t level,
    const MobSkillLevelData& data) {
  const MobSkillEntry* entry = GetMobSkill(skill_id);
  if (entry == nullptr) {
    return MobSkillLevelSupply::kUnknownSkill;
  }
  const MobSkillLevelData* current = entry->GetLevelData(level);
  if (current == nullptr) {
    return MobSkillLevelSupply::kNoLevelSlot;
  }
  if (current->supplied) {
    return MobSkillLevelSupply::kSuppliedTwice;
  }
  const WzProperty property = current->property;
  for (const WzProperty child : property) {
    if (child.name() != kMobSkillRegionNoteKey) {
      return MobSkillLevelSupply::kPopulated;
    }
  }
  const std::string_view region_note = current->info;
  MobSkillLevelData& slot = mob_skill_levels_[static_cast<size_t>(
      current - mob_skill_levels_.data())];
  slot = data;
  slot.info = region_note;
  slot.property = property;
  slot.supplied = true;
  return MobSkillLevelSupply::kSupplied;
}

const SkillEntry* SkillInfo::GetSkill(const int32_t skill_id) const {
  return skill_index_.Lookup(entries_, skill_id);
}

bool SkillInfo::IsFinalAttackSkill(const int32_t skill_id) const {
  return std::ranges::binary_search(final_attack_skills_, skill_id);
}

int32_t SkillInfo::GetExceedSkillParent(const int32_t skill_id) const {
  const auto found = std::ranges::lower_bound(
      exceed_parents_, skill_id, {}, &std::pair<int32_t, int32_t>::first);
  return found != exceed_parents_.end() && found->first == skill_id
             ? found->second
             : 0;
}

bool SkillInfo::IsExceedSkill(const int32_t skill_id) const {
  return GetExceedSkillParent(skill_id) != 0 ||
         !GetExceedSteps(skill_id).empty();
}

std::span<const ExceedStep> SkillInfo::GetExceedSteps(
    const int32_t parent) const {
  const auto [first, last] =
      std::ranges::equal_range(exceed_steps_, parent, {}, &ExceedStep::parent);
  return {first, last};
}

const SkillInfo& SkillInfo::Get() { return GameData::Get().skill_info(); }

}  // namespace lonems::wz
