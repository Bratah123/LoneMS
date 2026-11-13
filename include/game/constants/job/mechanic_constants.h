#ifndef LONEMS_GAME_CONSTANTS_JOB_MECHANIC_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_MECHANIC_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

// How long after a Rocket Booster launch its landing CP 105 is accepted
inline constexpr std::chrono::milliseconds kRocketBoosterLandingWindow{3000};
// The most mobs one Homing Beacon cast may name, above any skill's count
inline constexpr size_t kMaxHomingBeaconTargets = 8;
// The most rockets one cast sends: every target under Full Spread
inline constexpr size_t kMaxHomingBeaconAtoms = 16;
// The slack on the beacon rect, for the mobs moving since the client looked
inline constexpr int32_t kHomingBeaconTargetSlack = 100;
// The record quest 23016's start script writes the mech's hue in
inline constexpr uint16_t kMechanicHueQuest = 23016;
inline constexpr std::string_view kMechanicHueKey = "hue";
// A hue rotation in degrees. SetMechanicHUE 0x579BC0 reads 0 as no hue
inline constexpr int32_t kMechanicHueMin = 1;
inline constexpr int32_t kMechanicHueMax = 359;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_MECHANIC_CONSTANTS_H_
