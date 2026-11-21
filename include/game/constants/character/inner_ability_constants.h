#ifndef LONEMS_GAME_CONSTANTS_CHARACTER_INNER_ABILITY_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_CHARACTER_INNER_ABILITY_CONSTANTS_H_

#include <array>
#include <cstdint>
#include <string_view>
#include <utility>

namespace lonems::game::constants {

// Skill.wz 7000.img holds the abilities 70000000 to 70000062
inline constexpr int32_t kFirstInnerAbilitySkillId = 70000000;

// The lowest grade each ability rolls at, from 70000000 on, no client source
inline constexpr std::array<uint8_t, 63> kInnerAbilityLowestGrade{
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 0, 0, 0, 0,
    0, 0, 0, 0, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 2, 1, 0, 0, 1, 2, 2,
    2, 1, 1, 3, 3, 3, 1, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

// The ability's index in kInnerAbilityLowestGrade, -1 when it is not one
[[nodiscard]] constexpr int32_t GetInnerAbilityIndex(const int32_t skill_id) {
  const int32_t index = skill_id - kFirstInnerAbilitySkillId;
  return index >= 0 && std::cmp_less(index, kInnerAbilityLowestGrade.size())
             ? index
             : -1;
}

// Chances out of kInnerAbilityChanceWhole, indexed by the grade before
inline constexpr int32_t kInnerAbilityChanceWhole = 1000;
inline constexpr std::array<int32_t, 4> kHonorResetGradeUp{150, 30, 5, 0};
inline constexpr std::array<int32_t, 4> kAbilityCirculatorGradeUp{150, 30, 0,
                                                                  0};
inline constexpr std::array<int32_t, 4> kAbilityCirculatorGradeDown{0, 100, 100,
                                                                    0};
inline constexpr std::array<int32_t, 4> kMiracleCirculatorGradeUp{0, 50, 10, 0};
// A line after the first keeps the grade at this chance, else it is one lower
inline constexpr int32_t kInnerAbilitySameGradeLine = 250;

// Honor EXP the last hitter of a mob kill gains
inline constexpr int32_t kHonorExpPerMobKill = 1;
inline constexpr int32_t kHonorExpPerBossKill = 30;
// A mob more levels than this below the character gives no Honor EXP
inline constexpr int32_t kHonorExpMobLevelGap = 20;
// Honor EXP earned in total for each Honor Level
inline constexpr int32_t kHonorExpPerHonorLevel = 1000;
// The Circulator each Honor Level gives, which LP 230 always names
inline constexpr int32_t kHonorLevelCirculatorItemId = 2702000;
// Quest 3994 completes once this record is "1": a Circulator to claim
inline constexpr uint16_t kUnclaimedCirculatorQuestRecord = 3995;
inline constexpr std::string_view kUnclaimedCirculatorValue = "1";

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_CHARACTER_INNER_ABILITY_CONSTANTS_H_
