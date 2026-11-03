#ifndef LONEMS_GAME_CHARACTER_COSMETIC_COSMETIC_H_
#define LONEMS_GAME_CHARACTER_COSMETIC_COSMETIC_H_

#include <cstddef>
#include <cstdint>
#include <span>

namespace lonems::game::character {

// sub_C49310 0xC49310 reads the AskAvatarEx candidate count as a u8
inline constexpr size_t kMaxAvatarCandidates = 255;

enum class LookKind : uint8_t { kSkin, kFace, kHair };

// sub_15C4EE0 0x15C4EE0 -> CUtilDlgEx+428: id / 10000 is 2 face, 3 hair
[[nodiscard]] LookKind LookKindOf(int32_t id);

[[nodiscard]] bool IsValidLook(LookKind kind, int32_t id);

// sub_15C4EE0 0x15C4EE0 recolours a hair list unless it starts at the style
[[nodiscard]] int32_t ShownAvatarCandidate(std::span<const int32_t> candidates,
                                           size_t index, int32_t current_hair);

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_COSMETIC_COSMETIC_H_
