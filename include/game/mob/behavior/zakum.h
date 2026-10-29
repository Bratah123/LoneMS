#ifndef LONEMS_GAME_MOB_BEHAVIOR_ZAKUM_H_
#define LONEMS_GAME_MOB_BEHAVIOR_ZAKUM_H_

#include <array>
#include <cstdint>

namespace lonems::game::mob {

// Zakum's three bodies, each the Mob.wz revive of the one before
inline constexpr int32_t kZakumFirstBody = 8800000;
inline constexpr int32_t kZakumSecondBody = 8800001;
inline constexpr int32_t kZakumLastBody = 8800002;
inline constexpr std::array<int32_t, 8> kZakumArms{
    8800003, 8800004, 8800005, 8800006, 8800007, 8800008, 8800009, 8800010};

}  // namespace lonems::game::mob

#endif  // LONEMS_GAME_MOB_BEHAVIOR_ZAKUM_H_
