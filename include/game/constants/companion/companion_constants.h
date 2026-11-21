#ifndef LONEMS_GAME_CONSTANTS_COMPANION_COMPANION_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_COMPANION_COMPANION_CONSTANTS_H_

#include <cstdint>

namespace lonems::game::constants {

// CDragon::OnCreated 0x6EB0E0 move action via _ZtlSecureTear, stand is 4 >> 1
inline constexpr uint8_t kCompanionStandAction = 4;

// A companion path may end this far from its owner's server position
inline constexpr int32_t kCompanionMaxOwnerDistanceX = 600;
inline constexpr int32_t kCompanionMaxOwnerDistanceY = 300;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_COMPANION_COMPANION_CONSTANTS_H_
