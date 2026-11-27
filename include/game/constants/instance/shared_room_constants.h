#ifndef LONEMS_GAME_CONSTANTS_INSTANCE_SHARED_ROOM_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_INSTANCE_SHARED_ROOM_CONSTANTS_H_

#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

inline constexpr int32_t kMinSharedRoomCapacity = 1;
inline constexpr size_t kMaxSharedRoomTextLength = 255;
inline constexpr size_t kMaxOutsideReactors = 4;

}

#endif
