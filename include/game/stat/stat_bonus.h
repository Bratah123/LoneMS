#ifndef LONEMS_GAME_STAT_STAT_BONUS_H_
#define LONEMS_GAME_STAT_STAT_BONUS_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "game/stat/basic_stat.h"

namespace lonems::game::character {
class CharacterData;
struct CharacterCard;
struct FarmMonster;
}  // namespace lonems::game::character

namespace lonems::game::stat {

// 3 decks of 3 cards plus every deck skill of each, the farm groups alike
inline constexpr size_t kMaxApplySkills = 64;

// ZArray<APPLYCARDSKILL> and ZArray<APPLY_FARM_PSD>: skill id and level
struct ApplySkillList {
  std::array<ApplySkill, kMaxApplySkills> skills{};
  size_t count = 0;

  [[nodiscard]] std::span<const ApplySkill> view() const {
    return std::span(skills).first(count);
  }
  [[nodiscard]] std::span<ApplySkill> mutable_view() {
    return std::span(skills).first(count);
  }
  // Drops the skill once the list is full
  void Push(ApplySkill skill);
};

// CharacterCard_GetRankByLevelAndJob 0x5ECC50: 0 to 4, B to SS from 1
[[nodiscard]] int32_t GetCharacterCardRank(int32_t level, int32_t job);

// CCharacterCardMan::GetApplySkillList 0x5EE540 over Etc/CharacterCard.img
[[nodiscard]] ApplySkillList GetCharacterCardApplySkills(
    const character::CharacterCard& card);

// CFarmPotentialMan::GetApplySkillList 0x76F040 over Etc/FarmPotential.img
[[nodiscard]] ApplySkillList GetFarmApplySkills(
    std::span<const character::FarmMonster> monsters, int64_t now);

// CharacterData::GetMonsterBattleInGameAbillityRate 0x6B09E0
[[nodiscard]] int32_t GetMonsterBattleInGameAbilityRate(
    const character::CharacterData& character);

}  // namespace lonems::game::stat

#endif  // LONEMS_GAME_STAT_STAT_BONUS_H_
