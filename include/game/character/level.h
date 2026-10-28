#ifndef LONEMS_GAME_CHARACTER_LEVEL_H_
#define LONEMS_GAME_CHARACTER_LEVEL_H_

#include <cstdint>

#include "game/character/character_stat.h"
#include "game/constants/level_constants.h"

namespace lonems::game::character {

// get_next_level_exp 0xD02F90 returns this above level 250
inline constexpr int64_t kNoNextLevelExp = -1;

// NEXTLEVEL::NEXTLEVEL 0xD00A10 through get_next_level_exp 0xD02F90
[[nodiscard]] int64_t GetNextLevelExp(int32_t level);
// The EXP a death takes at this level, 0 at the max level
[[nodiscard]] int64_t GetDeathExpLoss(int32_t level);

// is_no_mana_job 0xD01200
[[nodiscard]] bool IsNoManaJob(int32_t job);

// CanIncMHPorMMP 0x12C9870: AP into max HP or MP from level 20
[[nodiscard]] bool CanIncMhpOrMmp(int32_t job, int32_t level);

// CUIStat::Draw 0x12D2820 covers the AP buttons of a beginner up to this level
inline constexpr int32_t kAutoApMaxLevel = 10;

enum class BeginnerApRule : uint8_t { kNone, kStrThenDex, kLowestMainStat };

// CUIStat::AutoApUp 0x12CB6D0 spends STR then DEX and skips the other jobs
[[nodiscard]] BeginnerApRule GetBeginnerApRule(int32_t job, int32_t level);
// The cs flags of the stats kLowestMainStat spends AP on, 0 for none
[[nodiscard]] uint64_t GetBeginnerMainStats(int32_t job);

// What one level up adds. Server data, not in the client
struct LevelUpGain {
  int16_t ap = 0;
  int32_t sp = 0;
  int32_t max_hp = 0;
  int32_t max_mp = 0;
};

[[nodiscard]] LevelUpGain GetLevelUpGain(int32_t job);

// The ExtendSP book SP goes to, 0 when the job uses the single u16 SP
[[nodiscard]] uint8_t GetSpBook(int32_t job);
[[nodiscard]] int32_t GetSp(const CharacterStat& stat, uint8_t book);
// False when the book would go negative or ExtendSP has no free set
[[nodiscard]] bool IncSp(CharacterStat& stat, uint8_t book, int32_t delta);

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_LEVEL_H_
