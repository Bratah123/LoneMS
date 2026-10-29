#ifndef LONEMS_GAME_CONSTANTS_REWARD_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_REWARD_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// A reward chance is in millionths, so this one always drops
inline constexpr int32_t kRewardProbMax = 1'000'000;

// The chance a mob with no meso entry drops mesos
inline constexpr int32_t kMesoDropProb = 600'000;
// A meso drop is level * [min, max] / 10 mesos, at least 1
inline constexpr int32_t kMesoPerLevelMin = 30;
inline constexpr int32_t kMesoPerLevelMax = 60;
inline constexpr int32_t kMesoPerLevelDivisor = 10;
// Bosses drop mesos only from their own meso entry
inline constexpr bool kBossUsesMesoRule = false;

// ExpBuffRate n is the whole EXP percent, so only the part past this adds
inline constexpr int32_t kExpBuffRateWhole = 100;

// At most this many drops come from one kill
inline constexpr size_t kMaxRewardsPerKill = 128;
// The gap between two drops of one kill, in pixels
inline constexpr int32_t kDropSpacing = 25;

// A drop leaves the field this long after it appeared
inline constexpr std::chrono::seconds kDropExpireTime{180};
// Only the owner may pick a drop up for this long
inline constexpr std::chrono::seconds kDropOwnershipTime{15};
// The most drops one field holds, the oldest expires first
inline constexpr size_t kMaxDropsPerField = 500;
// How far a pickup may be from the drop, in pixels
inline constexpr int32_t kDropPickUpRangeX = 150;
inline constexpr int32_t kDropPickUpRangeY = 100;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_REWARD_CONSTANTS_H_
