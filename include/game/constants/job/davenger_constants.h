#ifndef LONEMS_GAME_CONSTANTS_JOB_DAVENGER_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_DAVENGER_CONSTANTS_H_

#include <chrono>
#include <cstdint>

namespace lonems::game::constants {

// DoActiveSkill 0x154C6C1 mov ebx, 14h: the Overload cap without 30010230
inline constexpr int32_t kDAvengerOverloadCapDefault = 20;
// The Overload an Exceed attack that hit a mob adds
inline constexpr int32_t kOverloadPerExceedHit = 1;
// The extra Overload when the attack's Exceed skill differs from the last one
inline constexpr int32_t kOverloadParentSwitchBonus = 1;
// How long after Shield Charge its blast 31211011 is accepted for free
inline constexpr std::chrono::milliseconds kShieldChargeBlastWindow{3000};
// How far outside its rect a Nether Shield target may stand at the CP 229
inline constexpr int32_t kNetherShieldTargetSlack = 100;
// How far past the range of 31221014 a bounce target may stand
inline constexpr int32_t kNetherShieldBounceSlack = 50;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_DAVENGER_CONSTANTS_H_
