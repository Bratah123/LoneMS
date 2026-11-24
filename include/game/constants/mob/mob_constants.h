#ifndef LONEMS_GAME_CONSTANTS_MOB_MOB_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_MOB_MOB_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

inline constexpr int32_t kMinMobTeleportStep = 300;

inline constexpr std::array kBanbanBossMobTemplates = {8910000, 8910100,
                                                       9990033};

inline constexpr std::array<uint16_t, 2> kMobTimeZoneStartDelays = {6, 8};

inline constexpr size_t kMaxAttackCallSkills = 4;
inline constexpr size_t kMaxQueuedCallSkills = 64;

inline constexpr std::chrono::milliseconds kMobChainStaleMs{10000};
inline constexpr std::chrono::milliseconds kMobChainStepHitSlack{1000};

}

#endif
