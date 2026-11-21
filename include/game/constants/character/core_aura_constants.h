#ifndef LONEMS_GAME_CONSTANTS_CHARACTER_CORE_AURA_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_CHARACTER_CORE_AURA_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstdint>

namespace lonems::game::constants {

// The aura's stats come at this level, its first rank
inline constexpr int32_t kCoreAuraFirstLevel = 30;
// The rank the level gives rises by one every this many levels after 20
inline constexpr int32_t kCoreAuraRankLevelBase = 20;
inline constexpr int32_t kCoreAuraRankLevelStep = 10;
// Level 120's rank, the highest a level alone gives
inline constexpr int32_t kCoreAuraMaxLevelRank = 10;
// CUICoreAura::Draw's dot/<n> colours 0-13, the highest a dust may raise to
inline constexpr int32_t kCoreAuraMaxRank = 13;
// The one cap of all six stats, 3 + 3 per rank (6 at rank 1, 42 at rank 13)
inline constexpr int32_t kCoreAuraStatCapBase = 3;
inline constexpr int32_t kCoreAuraStatCapPerRank = 3;
// The level from which a dust may move the rank, with Jett's Core worn
inline constexpr int32_t kCoreAuraRankMoveLevel = 120;
// Jett's Core 1352303, the full Core a rank move needs
inline constexpr int32_t kJettFullCoreItemId = 1352303;
// The percent chance a dust that may move the rank moves it
inline constexpr int32_t kCoreAuraRankMoveChance = 30;
// A refresh's reroll, the lowest dust grade
inline constexpr int32_t kCoreAuraRefreshGrade = 1;
// Supernova Dust's grade: from it on, a rank move only goes up
inline constexpr int32_t kCoreAuraRaiseOnlyGrade = 4;
// Condensed Supernova Dust's grade: every stat at the cap, the rank kept
inline constexpr int32_t kCoreAuraMaxStatGrade = 5;

struct CoreAuraRollFloor {
  int32_t grade = 0;
  // Of the cap, the lowest value one stat rolls
  int32_t floor_permille = 0;
};
// A grade between two rows uses the lower one
inline constexpr auto kCoreAuraRollFloors = std::to_array<CoreAuraRollFloor>({
    {.grade = 1, .floor_permille = 0},
    {.grade = 2, .floor_permille = 250},
    {.grade = 4, .floor_permille = 500},
    {.grade = 5, .floor_permille = 1000},
});
inline constexpr int32_t kCoreAuraPermille = 1000;

// StringPool 10113: a reconfigure resets the stat period to one day
inline constexpr std::chrono::hours kCoreAuraPeriod{24};
// CoreAura's trailing u8, 1 draws the remaining time (StringPool 10110)
inline constexpr uint8_t kCoreAuraShowRemainTime = 1;
// expire_extended: an extendLimit solidifier locked it, once
inline constexpr uint8_t kCoreAuraExtended = 1;
inline constexpr uint8_t kCoreAuraNotExtended = 0;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_CHARACTER_CORE_AURA_CONSTANTS_H_
