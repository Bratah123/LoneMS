#ifndef LONEMS_GAME_CHARACTER_NON_COMBAT_STAT_H_
#define LONEMS_GAME_CHARACTER_NON_COMBAT_STAT_H_

#include <array>
#include <cstddef>
#include <cstdint>

namespace lonems::game::character {

// NonCombatStat_GetLevelFromExp 0xD02C30: trait levels run 0 to 100
inline constexpr int32_t kNonCombatStatMaxLevel = 100;

// NONCOMBATSTAT_NEXTLEVEL 0x1E2AC68 (ctor 0xD007B0): exp to reach each level
inline constexpr std::array<int32_t, kNonCombatStatMaxLevel + 1>
    kNonCombatStatNextLevel = {
        0,     20,    46,    80,    124,   181,   255,   351,   476,   639,
        851,   1084,  1340,  1622,  1932,  2273,  2648,  3061,  3515,  4014,
        4563,  5128,  5710,  6309,  6926,  7562,  8217,  8892,  9587,  10303,
        11040, 11788, 12547, 13317, 14099, 14893, 15699, 16517, 17347, 18189,
        19044, 19912, 20793, 21687, 22594, 23515, 24450, 25399, 26362, 27339,
        28331, 29338, 30360, 31397, 32450, 33519, 34604, 35705, 36823, 37958,
        39110, 40279, 41466, 42671, 43894, 45135, 46395, 47674, 48972, 50289,
        51626, 52967, 54312, 55661, 57014, 58371, 59732, 61097, 62466, 63839,
        65216, 66597, 67982, 69371, 70764, 72161, 73562, 74967, 76376, 77789,
        79206, 80627, 82052, 83481, 84914, 86351, 87792, 89237, 90686, 92139,
        93596};

// NonCombatStat_GetLevelFromExp 0xD02C30
[[nodiscard]] constexpr int32_t NonCombatStatLevelFromExp(const int32_t exp) {
  int32_t level = 0;
  while (level < kNonCombatStatMaxLevel &&
         exp >= kNonCombatStatNextLevel[static_cast<size_t>(level) + 1]) {
    ++level;
  }
  return level;
}

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_NON_COMBAT_STAT_H_
