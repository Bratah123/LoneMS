#ifndef LONEMS_GAME_CONSTANTS_BOSS_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_BOSS_CONSTANTS_H_

#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

// Zakum's body rises on the altar floor, under the boss reactor
inline constexpr int32_t kZakumSpawnX = -10;
inline constexpr int32_t kZakumSpawnY = -220;
// The altar reactor script's signal once the Eye of Fire is offered
inline constexpr int32_t kZakumSummonSignal = 1;

inline constexpr int32_t kHorntailSummonX = 71;
inline constexpr int32_t kHorntailSummonY = 250;
inline constexpr int32_t kChaosHorntailSummonX = 128;
inline constexpr int32_t kChaosHorntailSummonY = 250;

inline constexpr bool kHorntailHeadTrembleHeavy = false;
inline constexpr int32_t kHorntailHeadTrembleDelayMs = 0;
inline constexpr uint16_t kHorntailHeadTrembleForce = 10;
inline constexpr std::string_view kHorntailBgm = "Bgm14/HonTale";

inline constexpr int32_t kHorntailSummonHeadSignal = 1;
inline constexpr int32_t kHorntailNextRoomSignal = 2;
inline constexpr int32_t kHorntailSummonSignal = 3;

inline constexpr int32_t kChaosHorntailHpTagFirstStage = 8810118;
inline constexpr int32_t kChaosHorntailHpTagLastStage = 8810122;
inline constexpr int64_t kChaosHorntailHpTagUnit = 1000;

// Pink Bean's spawner stands where Map.wz places the five statues
inline constexpr int32_t kPinkBeanSpawnX = 5;
inline constexpr int32_t kPinkBeanSpawnY = -46;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_BOSS_CONSTANTS_H_
