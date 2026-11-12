#ifndef LONEMS_GAME_CHARACTER_COSMETIC_BEAUTY_ALBUM_H_
#define LONEMS_GAME_CHARACTER_COSMETIC_BEAUTY_ALBUM_H_

#include <cstdint>
#include <optional>

#include "game/character/character_records.h"
#include "game/character/character_stat.h"

namespace lonems::game::character {

// sub_E07BF0 0xE07BF0 and the Save / Extend callbacks: slot / 10000 is the kind
enum class BeautyAlbumKind : int32_t { kFace = 2, kHair = 3 };

// sub_E07BF0 0xE07BF0: a slot id is kind * 10000 + index
inline constexpr int32_t kBeautyAlbumSlotKindDivisor = 10'000;
// sub_E08290 0xE08290 checks and shows this meso price for a change
inline constexpr int64_t kBeautyAlbumChangePrice = 100'000;
// String.wz Cash.img 5552000 / 5553000: one coupon unlocks one slot
inline constexpr int32_t kBeautyAlbumSlotsPerCoupon = 1;

[[nodiscard]] std::optional<BeautyAlbumKind> BeautyAlbumKindOfSlot(
    int32_t slot);
[[nodiscard]] int32_t BeautyAlbumSlotIndex(int32_t slot);
[[nodiscard]] int32_t BeautyAlbumSlotId(BeautyAlbumKind kind, int32_t index);

// sub_6D9A30 0x6D9A30 then sub_58CED0 0x58CED0: item / 1000 % 10 is the kind
[[nodiscard]] std::optional<BeautyAlbumKind> BeautyAlbumSlotCouponKind(
    int32_t item_id);

// The unlocked slots, the base count plus the coupons used
[[nodiscard]] int32_t BeautyAlbumSlotCount(const CharacterDataEx& ex,
                                           BeautyAlbumKind kind);

// Null for an empty slot
[[nodiscard]] const BeautyAlbumSlot* FindBeautyAlbumSlot(
    const CharacterRecords& records, int32_t slot);

// The worn hair with its mix colours, or the worn face, kept in a slot
[[nodiscard]] BeautyAlbumSlot WornBeautyAlbumLook(const CharacterStat& stat,
                                                  BeautyAlbumKind kind,
                                                  int32_t slot);

[[nodiscard]] bool IsSameBeautyAlbumLook(const BeautyAlbumSlot& left,
                                         const BeautyAlbumSlot& right,
                                         BeautyAlbumKind kind);

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_COSMETIC_BEAUTY_ALBUM_H_
