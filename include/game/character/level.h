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

// is_no_mana_job 0xD01200
[[nodiscard]] bool IsNoManaJob(int32_t job);

// CanIncMHPorMMP 0x12C9870: AP into max HP or MP from level 20
[[nodiscard]] bool CanIncMhpOrMmp(int32_t job, int32_t level);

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
