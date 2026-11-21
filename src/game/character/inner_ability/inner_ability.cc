#include "game/character/inner_ability/inner_ability.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include "game/character/character_records.h"
#include "game/constants/character/inner_ability_constants.h"
#include "util/rng.h"
#include "wz/skill_info.h"

namespace lonems::game::character {

namespace {

namespace constants = game::constants;

constexpr auto kLegendary =
    static_cast<uint8_t>(CharacterPotentialGrade::kLegendary);
constexpr auto kUnique = static_cast<uint8_t>(CharacterPotentialGrade::kUnique);
constexpr auto kRare = static_cast<uint8_t>(CharacterPotentialGrade::kRare);

uint8_t Up(const uint8_t grade) { return static_cast<uint8_t>(grade + 1); }

uint8_t Down(const uint8_t grade) { return static_cast<uint8_t>(grade - 1); }

bool Rolls(util::Rng& rng, const int32_t chance) {
  return chance > 0 &&
         rng.NextInt(0, constants::kInnerAbilityChanceWhole - 1) < chance;
}

uint8_t RollGradeChange(const uint8_t grade,
                        const CharacterPotentialReset reset, util::Rng& rng) {
  const size_t index = std::min<size_t>(grade, kLegendary);
  switch (reset) {
    case CharacterPotentialReset::kHonor:
      return Rolls(rng, constants::kHonorResetGradeUp[index]) ? Up(grade)
                                                              : grade;
    case CharacterPotentialReset::kAbilityCirculator:
      if (Rolls(rng, constants::kAbilityCirculatorGradeUp[index])) {
        return std::min(Up(grade), kUnique);
      }
      return Rolls(rng, constants::kAbilityCirculatorGradeDown[index])
                 ? Down(grade)
                 : grade;
    case CharacterPotentialReset::kMiracleCirculator:
      return Rolls(rng, constants::kMiracleCirculatorGradeUp[index]) ? Up(grade)
                                                                     : grade;
  }
  return grade;
}

uint8_t RollOtherLineGrade(const uint8_t grade, util::Rng& rng) {
  if (grade == kRare || Rolls(rng, constants::kInnerAbilitySameGradeLine)) {
    return grade;
  }
  return Down(grade);
}

// The levels of a skill split evenly over its grades up to Legendary
std::optional<std::pair<int32_t, int32_t>> GetLevelBand(const size_t index,
                                                        const uint8_t grade) {
  const uint8_t lowest = constants::kInnerAbilityLowestGrade[index];
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(
      constants::kFirstInnerAbilitySkillId + static_cast<int32_t>(index));
  if (skill == nullptr || grade < lowest || grade > kLegendary) {
    return std::nullopt;
  }
  const int32_t max_level = skill->max_level();
  const int32_t bands = kLegendary + 1 - lowest;
  const int32_t band = grade - lowest;
  const int32_t low = (max_level * band / bands) + 1;
  const int32_t high = max_level * (band + 1) / bands;
  if (max_level <= 0 || high < low) {
    return std::nullopt;
  }
  return std::pair{low, high};
}

std::optional<CharacterPotentialSkill> RollLine(
    const uint8_t pos, const uint8_t grade,
    const std::span<const int32_t> taken_skill_ids, util::Rng& rng) {
  constexpr size_t kPoolSize = constants::kInnerAbilityLowestGrade.size();
  std::array<size_t, kPoolSize> candidates{};
  size_t count = 0;
  for (size_t index = 0; index < kPoolSize; ++index) {
    const int32_t skill_id =
        constants::kFirstInnerAbilitySkillId + static_cast<int32_t>(index);
    if (!std::ranges::contains(taken_skill_ids, skill_id) &&
        GetLevelBand(index, grade)) {
      candidates[count++] = index;
    }
  }
  if (count == 0) {
    return std::nullopt;
  }
  const size_t index = candidates[static_cast<size_t>(
      rng.NextInt(0, static_cast<int32_t>(count) - 1))];
  const std::optional<std::pair<int32_t, int32_t>> band =
      GetLevelBand(index, grade);
  if (!band) {
    return std::nullopt;
  }
  const auto [low, high] = *band;
  return CharacterPotentialSkill{
      .pos = pos,
      .skill_id =
          constants::kFirstInnerAbilitySkillId + static_cast<int32_t>(index),
      .skill_level = static_cast<uint8_t>(rng.NextInt(low, high)),
      .grade = grade};
}

}  // namespace

std::optional<uint8_t> GetCharacterPotentialGrade(
    const std::span<const CharacterPotentialSkill> lines) {
  if (lines.empty()) {
    return std::nullopt;
  }
  uint8_t grade = 0;
  for (size_t pos = kFirstCharacterPotentialPos; pos <= lines.size(); ++pos) {
    const auto line =
        std::ranges::find(lines, pos, &CharacterPotentialSkill::pos);
    if (line == lines.end()) {
      return std::nullopt;
    }
    grade = std::max(grade, line->grade);
  }
  return grade;
}

CharacterPotentialLines RollCharacterPotentialReset(
    const std::span<const CharacterPotentialSkill> lines,
    const CharacterPotentialReset reset, const bool rank_locked,
    const std::span<const int32_t> locked_positions, util::Rng& rng) {
  CharacterPotentialLines out;
  const std::optional<uint8_t> current = GetCharacterPotentialGrade(lines);
  if (!current || lines.size() > kMaxCharacterPotentialLines) {
    out.count = std::min(lines.size(), out.values.size());
    std::ranges::copy(lines.first(out.count), out.values.begin());
    return out;
  }
  const uint8_t grade =
      rank_locked ? *current : RollGradeChange(*current, reset, rng);
  std::array<int32_t, kMaxCharacterPotentialLines> taken{};
  size_t taken_count = 0;
  for (const CharacterPotentialSkill& line : lines) {
    if (std::ranges::contains(locked_positions, int32_t{line.pos})) {
      taken[taken_count++] = line.skill_id;
    }
  }
  for (size_t key = kFirstCharacterPotentialPos; key <= lines.size(); ++key) {
    const auto pos = static_cast<uint8_t>(key);
    const CharacterPotentialSkill& before =
        *std::ranges::find(lines, pos, &CharacterPotentialSkill::pos);
    CharacterPotentialSkill& after = out.values[out.count++];
    if (std::ranges::contains(locked_positions, int32_t{before.pos})) {
      after = before;
      continue;
    }
    const uint8_t line_grade = pos == kFirstCharacterPotentialPos
                                   ? grade
                                   : RollOtherLineGrade(grade, rng);
    const std::optional<CharacterPotentialSkill> rolled =
        RollLine(pos, line_grade, std::span(taken).first(taken_count), rng);
    after = rolled.value_or(before);
    if (taken_count < taken.size()) {
      taken[taken_count++] = after.skill_id;
    }
  }
  return out;
}

std::optional<CharacterPotentialSkill> RollNewCharacterPotentialLine(
    const std::span<const CharacterPotentialSkill> lines, util::Rng& rng) {
  if (lines.size() >= kMaxCharacterPotentialLines) {
    return std::nullopt;
  }
  std::array<int32_t, kMaxCharacterPotentialLines> taken{};
  size_t taken_count = 0;
  for (const CharacterPotentialSkill& line : lines) {
    taken[taken_count++] = line.skill_id;
  }
  const auto pos = static_cast<uint8_t>(lines.size() + 1);
  const uint8_t grade =
      lines.empty()
          ? kRare
          : RollOtherLineGrade(
                GetCharacterPotentialGrade(lines).value_or(kRare), rng);
  return RollLine(pos, grade, std::span(taken).first(taken_count), rng);
}

}  // namespace lonems::game::character
