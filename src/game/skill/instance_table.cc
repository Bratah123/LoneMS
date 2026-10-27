#include "game/skill/instance_table.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

namespace lonems::game::skill {

namespace {

// Server rule: one passive point every 10 levels
constexpr int32_t kHyperPassiveSpInterval = 10;
// Server rule: the last level that grants a passive point
constexpr int32_t kHyperPassiveSpLastLevel = 220;
// Skill.wz hyper 3 reqLev of every job's three actives
constexpr std::array<int32_t, 3> kHyperActiveSpLevels = {150, 170, 200};
// Skill.wz 11212.img hyper 3 reqLev: Beast Tamer has two actives
constexpr std::array<int32_t, 2> kHyperShamanActiveSpLevels = {150, 170};
// One hyper skill point per granting level
constexpr int32_t kHyperSpPerLevel = 1;

// The profession skills whose ids name their tables (Skill.wz 9200-9204)
constexpr std::array<std::string_view, 5> kMakingSkillTables = {
    "92000000", "92010000", "92020000", "92030000", "92040000"};
// Server rule: Herbalism and Mining always succeed
constexpr std::array<std::string_view, 2> kAlwaysSuccessMakingTables = {
    "92000000", "92010000"};
constexpr int32_t kMaxSuccessProb = 100;
// Server rule: each missing skill level costs 20 percent
constexpr int32_t kSuccessProbPerMissingLevel = 20;

bool Contains(const auto& list, const int32_t value) {
  return std::ranges::find(list, value) != list.end();
}

bool ContainsName(const auto& list, const std::string_view name) {
  return std::ranges::find(list, name) != list.end();
}

InstanceTableResult HyperSp(const int32_t row, const int32_t column,
                            const bool beast_tamer) {
  if (row < kHyperSkillStartLevel / kHyperSkillLevelInterval ||
      row > kHyperSkillEndLevel / kHyperSkillLevelInterval) {
    return {.right_result = true, .value = 0};
  }
  const int32_t level = row * kHyperSkillLevelInterval;
  bool grants = false;
  switch (static_cast<HyperSkillColumn>(column)) {
    case HyperSkillColumn::kPassiveStat:
    case HyperSkillColumn::kPassiveSkill:
      grants = level <= kHyperPassiveSpLastLevel &&
               (level - kHyperSkillStartLevel) % kHyperPassiveSpInterval == 0;
      break;
    case HyperSkillColumn::kActive:
      grants = beast_tamer ? Contains(kHyperShamanActiveSpLevels, level)
                           : Contains(kHyperActiveSpLevels, level);
      break;
    default:
      return {};
  }
  return {.right_result = true, .value = grants ? kHyperSpPerLevel : 0};
}

// MAKING_SKILL_RECIPE::GetSuccessProb 0xA38F60 asks row recipe level - 1
// and column skill level - 1
InstanceTableResult MakingSuccessProb(const std::string_view table,
                                      const int32_t row, const int32_t column) {
  if (row < 0 || column < 0) {
    return {};
  }
  if (ContainsName(kAlwaysSuccessMakingTables, table)) {
    return {.right_result = true, .value = kMaxSuccessProb};
  }
  const int32_t missing_levels = std::clamp(
      row - column, 0, kMaxSuccessProb / kSuccessProbPerMissingLevel);
  const int32_t prob =
      kMaxSuccessProb - (missing_levels * kSuccessProbPerMissingLevel);
  return {.right_result = true, .value = prob};
}

}  // namespace

InstanceTableResult GetInstanceTable(const std::string_view table,
                                     const int32_t row, const int32_t column) {
  if (table == kHyperTable) {
    return HyperSp(row, column, false);
  }
  if (table == kHyperShamanTable) {
    return HyperSp(row, column, true);
  }
  if (ContainsName(kMakingSkillTables, table)) {
    return MakingSuccessProb(table, row, column);
  }
  return {};
}

}  // namespace lonems::game::skill
