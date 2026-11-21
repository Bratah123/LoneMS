#ifndef LONEMS_GAME_CONSTANTS_CHARACTER_BEAUTY_ALBUM_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_CHARACTER_BEAUTY_ALBUM_CONSTANTS_H_

#include <cstdint>

namespace lonems::game::constants {

// Hair and face slots every character starts with
inline constexpr int32_t kBeautyAlbumBaseSlotCount = 10;
// The most hair or face slots coupons can unlock, sent as the album's limit
inline constexpr int32_t kBeautyAlbumMaxSlotCount = 100;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_CHARACTER_BEAUTY_ALBUM_CONSTANTS_H_
