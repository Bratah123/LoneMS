#ifndef LONEMS_GAME_CONSTANTS_BOSS_LOTUS_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_BOSS_LOTUS_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

inline constexpr size_t kLotusRoomCount = 3;
inline constexpr size_t kMaxLotusDebrisKinds = 5;
inline constexpr size_t kMaxLotusPendingEffects = 16;
inline constexpr size_t kMaxLotusDelayRects = 16;
inline constexpr size_t kMaxLotusBalls = 16;
inline constexpr size_t kMaxLotusSphereHits = 32;
inline constexpr size_t kMaxLotusBots = 8;
inline constexpr int32_t kLotusSlabColumnSlack = 150;
inline constexpr int32_t kLotusStrikeRectSlack = 10;
inline constexpr int32_t kLotusFloorAreaDepth = 10;
inline constexpr int32_t kLotusLaserStartAngles = 90;
inline constexpr int32_t kLotusPercent = 100;
inline constexpr std::chrono::milliseconds kLotusHitReportSlack{1000};
inline constexpr std::chrono::milliseconds kLotusDelayStepSlack{3000};
inline constexpr std::chrono::milliseconds kLotusPollPeriod{500};
inline constexpr std::chrono::milliseconds kLotusSpawnRetry{3000};
inline constexpr int32_t kMaxLotusSpawnAttempts = 5;

inline constexpr std::string_view kLotusCoreStartNotice =
    "The Black Heaven Core is starting to attack the intruder.";
inline constexpr std::string_view kLotusCoreStartSound =
    "BlackHeavenBoss/CoreStart";
inline constexpr std::string_view kLotusCoreEndSound =
    "BlackHeavenBoss/CoreEnd";
inline constexpr std::string_view kLotusWhiteOutSound =
    "BlackHeavenBoss/WhiteOut";
inline constexpr std::string_view kLotusSecondDeathScreen =
    "Map/Effect2.img/blackHeavenBossDie2";
inline constexpr std::string_view kLotusFinalDeathScreen =
    "Map/Effect2.img/blackHeavenBossDie3";
inline constexpr std::string_view kLotusFailScreen = "hillah/fail";

}

#endif
