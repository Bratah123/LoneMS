#ifndef LONEMS_GAME_CHARACTER_COSMETIC_COSMETIC_H_
#define LONEMS_GAME_CHARACTER_COSMETIC_COSMETIC_H_

#include <cstddef>
#include <cstdint>
#include <span>

namespace lonems::game::character {

// CScriptMan::OnAskAvatar 0xC49310 reads the AskAvatarEx count as a u8
inline constexpr size_t kMaxAvatarCandidates = 255;
// The client's character skin is Character.wz body 2000 + skin
inline constexpr int32_t kSkinBodyItemBase = 2000;
// A hair id's last digit is its colour
inline constexpr int32_t kHairColorDivisor = 10;

enum class LookKind : uint8_t { kSkin, kFace, kHair };

// CUtilDlgEx::SetUtilDlgEx_AVATAR 0x15C4EE0 +428: id / 10000 is 2 face, 3 hair
[[nodiscard]] LookKind LookKindOf(int32_t id);

[[nodiscard]] bool IsValidLook(LookKind kind, int32_t id);

// CUtilDlgEx::SetUtilDlgEx_AVATAR 0x15C4EE0: recolour unless led by the style
[[nodiscard]] int32_t ShownAvatarCandidate(std::span<const int32_t> candidates,
                                           size_t index, int32_t current_hair);

// OnAskAvatarRecolor 0xC470B0 passes SetUtilDlgEx_AVATAR a8 0: recolour
[[nodiscard]] int32_t ShownRecoloredCandidate(
    std::span<const int32_t> candidates, size_t index, int32_t current_hair);

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_COSMETIC_COSMETIC_H_
