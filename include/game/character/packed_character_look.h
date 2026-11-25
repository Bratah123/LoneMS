#ifndef LONEMS_GAME_CHARACTER_PACKED_CHARACTER_LOOK_H_
#define LONEMS_GAME_CHARACTER_PACKED_CHARACTER_LOOK_H_

#include <array>
#include <cstddef>
#include <cstdint>

#include "game/character/avatar_look.h"

namespace lonems::game::character {

inline constexpr size_t kPackedCharacterLookLength = 24;

using PackedCharacterLook = std::array<uint8_t, kPackedCharacterLookLength>;

// Inverse of PackedCharacterLook::UnpackTo 0x57A7A0. Unfit parts are empty
[[nodiscard]] PackedCharacterLook PackCharacterLook(const AvatarLook& look);

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_PACKED_CHARACTER_LOOK_H_
