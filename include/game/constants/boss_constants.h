#ifndef LONEMS_GAME_CONSTANTS_BOSS_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_BOSS_CONSTANTS_H_

#include <cstdint>

namespace lonems::game::constants {

// Zakum's body rises on the altar floor, under the boss reactor
inline constexpr int32_t kZakumSpawnX = -10;
inline constexpr int32_t kZakumSpawnY = -220;
// The altar reactor script's signal once the Eye of Fire is offered
inline constexpr int32_t kZakumSummonSignal = 1;

// Horntail's spawner stands mid cave, its parts and sink revive there
inline constexpr int32_t kHorntailSpawnX = 71;
inline constexpr int32_t kHorntailSpawnY = 250;

// Pink Bean's spawner stands where Map.wz places the five statues
inline constexpr int32_t kPinkBeanSpawnX = 5;
inline constexpr int32_t kPinkBeanSpawnY = -46;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_BOSS_CONSTANTS_H_
