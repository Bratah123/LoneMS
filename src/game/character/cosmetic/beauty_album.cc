#include "game/character/cosmetic/beauty_album.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>

#include "game/character/character_records.h"
#include "game/character/character_stat.h"
#include "game/constants/character/beauty_album_constants.h"

namespace lonems::game::character {

namespace {

// is_beauty_album_slot_coupon 0x6D9A30: item / 1000 is 5552 or 5553
constexpr int32_t kBeautyAlbumCouponFamilyDivisor = 1000;
constexpr int32_t kBeautyAlbumFaceCouponFamily = 5552;
constexpr int32_t kBeautyAlbumHairCouponFamily = 5553;

}  // namespace

std::optional<BeautyAlbumKind> BeautyAlbumKindOfSlot(const int32_t slot) {
  if (slot < 0) {
    return std::nullopt;
  }
  switch (slot / kBeautyAlbumSlotKindDivisor) {
    case std::to_underlying(BeautyAlbumKind::kFace):
      return BeautyAlbumKind::kFace;
    case std::to_underlying(BeautyAlbumKind::kHair):
      return BeautyAlbumKind::kHair;
    default:
      return std::nullopt;
  }
}

int32_t BeautyAlbumSlotIndex(const int32_t slot) {
  return slot % kBeautyAlbumSlotKindDivisor;
}

int32_t BeautyAlbumSlotId(const BeautyAlbumKind kind, const int32_t index) {
  return (std::to_underlying(kind) * kBeautyAlbumSlotKindDivisor) + index;
}

std::optional<BeautyAlbumKind> BeautyAlbumSlotCouponKind(
    const int32_t item_id) {
  switch (item_id / kBeautyAlbumCouponFamilyDivisor) {
    case kBeautyAlbumFaceCouponFamily:
      return BeautyAlbumKind::kFace;
    case kBeautyAlbumHairCouponFamily:
      return BeautyAlbumKind::kHair;
    default:
      return std::nullopt;
  }
}

int32_t BeautyAlbumSlotCount(const CharacterDataEx& ex,
                             const BeautyAlbumKind kind) {
  const int32_t extend = kind == BeautyAlbumKind::kHair
                             ? ex.beauty_album_hair_slot_extend
                             : ex.beauty_album_face_slot_extend;
  return std::clamp(constants::kBeautyAlbumBaseSlotCount + extend, 0,
                    constants::kBeautyAlbumMaxSlotCount);
}

const BeautyAlbumSlot* FindBeautyAlbumSlot(const CharacterRecords& records,
                                           const int32_t slot) {
  const auto found = std::ranges::find(records.beauty_album_slots, slot,
                                       &BeautyAlbumSlot::slot);
  if (found == records.beauty_album_slots.end() || found->look == 0) {
    return nullptr;
  }
  return &*found;
}

BeautyAlbumSlot WornBeautyAlbumLook(const CharacterStat& stat,
                                    const BeautyAlbumKind kind,
                                    const int32_t slot) {
  if (kind == BeautyAlbumKind::kFace) {
    return BeautyAlbumSlot{.slot = slot, .look = stat.face};
  }
  return BeautyAlbumSlot{.slot = slot,
                         .look = stat.hair,
                         .mix_base_hair_color = stat.mix_base_hair_color,
                         .mix_add_hair_color = stat.mix_add_hair_color,
                         .mix_hair_base_prob = stat.mix_hair_base_prob};
}

bool IsSameBeautyAlbumLook(const BeautyAlbumSlot& left,
                           const BeautyAlbumSlot& right,
                           const BeautyAlbumKind kind) {
  if (left.look != right.look) {
    return false;
  }
  return kind == BeautyAlbumKind::kFace ||
         (left.mix_base_hair_color == right.mix_base_hair_color &&
          left.mix_add_hair_color == right.mix_add_hair_color &&
          left.mix_hair_base_prob == right.mix_hair_base_prob);
}

}  // namespace lonems::game::character
