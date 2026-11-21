#ifndef LONEMS_GAME_CONSTANTS_CHARACTER_DAMAGE_SKIN_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_CHARACTER_DAMAGE_SKIN_CONSTANTS_H_

#include <algorithm>
#include <array>
#include <cstdint>

namespace lonems::game::constants {

// CUserLocal_UpdateDamageSkin 0x14ABE70 sends 0 for the default numbers
inline constexpr int32_t kDefaultDamageSkin = 0;

// Effect.wz BasicEff.img/damageSkin, CAnimationDisplayer::GetDamageSkin
inline constexpr std::array<int32_t, 52> kDamageSkinIds = {
    1,    2,    3,    4,    5,    6,    7,    8,    9,    10,   11,
    12,   13,   14,   15,   16,   17,   18,   19,   20,   1001, 1002,
    1003, 1004, 1005, 1006, 1007, 1010, 1011, 1012, 1015, 1016, 1017,
    1018, 1019, 1020, 1021, 1024, 1025, 1026, 1027, 1028, 1031, 1032,
    1033, 1034, 1035, 1036, 1037, 1038, 1039, 1040,
};

static_assert(std::ranges::is_sorted(kDamageSkinIds));

// An id with no art makes CUserLocal::Update send CP 120 every frame
[[nodiscard]] constexpr bool IsDamageSkin(const int32_t skin) {
  return skin == kDefaultDamageSkin ||
         std::ranges::binary_search(kDamageSkinIds, skin);
}

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_CHARACTER_DAMAGE_SKIN_CONSTANTS_H_
