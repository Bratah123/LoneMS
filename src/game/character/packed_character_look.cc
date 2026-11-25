#include "game/character/packed_character_look.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <utility>

#include "game/item/body_part.h"

namespace lonems::game::character {

namespace {

// PackedCharacterLook::UnpackTo 0x57A7A0 switches on byte 23, the layout
inline constexpr size_t kPackedLookVersionByte = 23;
// PackedCharacterLook::UnpackTo 0x57A7A0 case 10: the widest digit fields
inline constexpr uint8_t kPackedLookVersion = 10;
inline constexpr int kPackedIndexBits = 10;
// PackedCharacterLook::UnpackTo 0x57A7A0: an index of 1023 is an empty slot
inline constexpr uint32_t kPackedEmptyIndex = 1023;
inline constexpr int32_t kPackedIdsPerDigit = 1000;
inline constexpr int32_t kItemIdsPerCategory = 10000;

inline constexpr int32_t kPackedFaceBase = 20000;
inline constexpr int32_t kPackedHairBase = 30000;
inline constexpr int32_t kPackedCapBase = 1000000;
inline constexpr int32_t kPackedFaceAccBase = 1010000;
inline constexpr int32_t kPackedEyeAccBase = 1020000;
inline constexpr int32_t kPackedEarAccBase = 1030000;
inline constexpr int32_t kPackedCoatCategory = 104;
inline constexpr int32_t kPackedLongcoatCategory = 105;
inline constexpr int32_t kPackedPantsBase = 1060000;
inline constexpr int32_t kPackedShoesBase = 1070000;
inline constexpr int32_t kPackedGlovesBase = 1080000;
inline constexpr int32_t kPackedCapeBase = 1100000;
inline constexpr int32_t kPackedWeaponBase = 1000000;
inline constexpr int32_t kPackedWeaponStickerBase = 1700000;

// PackedCharacterLook::UnpackTo 0x57A7A0: shield selector 1, 2, 3 categories
inline constexpr std::array<int32_t, 3> kPackedShieldCategories = {109, 134,
                                                                   135};
// PackedCharacterLook::UnpackTo 0x57A7A0 weapon category table 0x1DFE348
inline constexpr std::array<int32_t, 32> kPackedWeaponCategories = {
    0,  30, 31, 32, 33, 37, 38, 40, 41, 42, 43, 44, 45, 46, 47, 48,
    49, 39, 34, 52, 53, 35, 36, 21, 22, 54, 55, 23, 24, 56, 57, 25};

struct PackedItemId {
  uint32_t index = kPackedEmptyIndex;
  uint32_t digit = 0;
};

class PackedLookWriter {
 public:
  explicit PackedLookWriter(PackedCharacterLook& out) : out_(out) {}

  void Write(const uint32_t value, const int bits) {
    for (int bit = 0; bit < bits; ++bit) {
      if (((value >> bit) & 1U) != 0) {
        out_[position_ / kBitsPerByte] |=
            static_cast<uint8_t>(1U << (position_ % kBitsPerByte));
      }
      ++position_;
    }
  }

  void WriteItem(const PackedItemId id, const int digit_bits) {
    Write(id.index, kPackedIndexBits);
    Write(id.digit, digit_bits);
  }

 private:
  static constexpr size_t kBitsPerByte = 8;
  PackedCharacterLook& out_;
  size_t position_ = 0;
};

// id = base + 1000 * digit + index, empty when the digit does not fit
[[nodiscard]] PackedItemId SplitPackedId(const int32_t id, const int32_t base,
                                         const int digit_bits) {
  const int32_t rest = id - base;
  if (id <= 0 || rest < 0 || rest >= (1 << digit_bits) * kPackedIdsPerDigit) {
    return {};
  }
  return {.index = static_cast<uint32_t>(rest % kPackedIdsPerDigit),
          .digit = static_cast<uint32_t>(rest / kPackedIdsPerDigit)};
}

[[nodiscard]] int32_t CategoryOf(const int32_t item_id) {
  return item_id / kItemIdsPerCategory;
}

[[nodiscard]] int32_t PartOf(const AvatarLook& look,
                             const item::BodyPart part) {
  return look.hair_equip[std::to_underlying(part)];
}

void WriteCoat(PackedLookWriter& writer, const int32_t coat) {
  const bool longcoat = CategoryOf(coat) == kPackedLongcoatCategory;
  writer.Write(longcoat ? 1 : 0, 1);
  const bool fits = longcoat || CategoryOf(coat) == kPackedCoatCategory;
  writer.WriteItem(
      fits ? SplitPackedId(coat, CategoryOf(coat) * kItemIdsPerCategory, 4)
           : PackedItemId{},
      4);
}

void WriteShield(PackedLookWriter& writer, const int32_t shield) {
  const auto* const found =
      std::ranges::find(kPackedShieldCategories, CategoryOf(shield));
  if (shield <= 0 || found == kPackedShieldCategories.end()) {
    writer.Write(0, 2);
    writer.WriteItem({}, 4);
    return;
  }
  writer.Write(static_cast<uint32_t>(
                   std::distance(kPackedShieldCategories.begin(), found) + 1),
               2);
  writer.WriteItem(SplitPackedId(shield, *found * kItemIdsPerCategory, 4), 4);
}

void WriteWeapon(PackedLookWriter& writer, const int32_t weapon,
                 const int32_t sticker) {
  const int32_t category = CategoryOf(weapon) % 100;
  const auto* const found =
      weapon > 0 ? std::ranges::find(kPackedWeaponCategories.begin() + 1,
                                     kPackedWeaponCategories.end(), category)
                 : kPackedWeaponCategories.end();
  const bool known = found != kPackedWeaponCategories.end();
  const bool sticker_shown = known && sticker > 0;
  writer.Write(sticker_shown ? 1 : 0, 1);
  if (sticker_shown) {
    writer.WriteItem(SplitPackedId(sticker, kPackedWeaponStickerBase, 2), 2);
  } else {
    writer.WriteItem(
        known ? SplitPackedId(weapon - (category * kItemIdsPerCategory),
                              kPackedWeaponBase, 2)
              : PackedItemId{},
        2);
  }
  writer.Write(known ? static_cast<uint32_t>(std::distance(
                           kPackedWeaponCategories.begin(), found))
                     : 0,
               5);
}

}  // namespace

PackedCharacterLook PackCharacterLook(const AvatarLook& look) {
  PackedCharacterLook packed{};
  PackedLookWriter writer(packed);
  using item::BodyPart;
  writer.Write(look.gender, 1);
  writer.Write(look.skin, 4);
  writer.WriteItem(SplitPackedId(look.face, kPackedFaceBase, 3), 3);
  writer.WriteItem(SplitPackedId(look.hair(), kPackedHairBase, 4), 4);
  writer.WriteItem(
      SplitPackedId(PartOf(look, BodyPart::kCap), kPackedCapBase, 3), 3);
  writer.WriteItem(
      SplitPackedId(PartOf(look, BodyPart::kFaceAcc), kPackedFaceAccBase, 2),
      2);
  writer.WriteItem(
      SplitPackedId(PartOf(look, BodyPart::kEyeAcc), kPackedEyeAccBase, 2), 2);
  writer.WriteItem(
      SplitPackedId(PartOf(look, BodyPart::kEarAcc), kPackedEarAccBase, 2), 2);
  WriteCoat(writer, PartOf(look, BodyPart::kClothes));
  writer.WriteItem(
      SplitPackedId(PartOf(look, BodyPart::kPants), kPackedPantsBase, 2), 2);
  writer.WriteItem(
      SplitPackedId(PartOf(look, BodyPart::kShoes), kPackedShoesBase, 2), 2);
  writer.WriteItem(
      SplitPackedId(PartOf(look, BodyPart::kGloves), kPackedGlovesBase, 2), 2);
  writer.WriteItem(
      SplitPackedId(PartOf(look, BodyPart::kCape), kPackedCapeBase, 2), 2);
  WriteShield(writer, PartOf(look, BodyPart::kShield));
  const int32_t weapon = PartOf(look, BodyPart::kWeapon);
  WriteWeapon(writer, weapon != 0 ? weapon : look.weapon_id,
              look.weapon_sticker_id);
  // PackedCharacterLook::UnpackTo 0x57A7A0 version 5+ last bit
  writer.Write(look.draw_elf_ear ? 1U : 0U, 1);
  packed[kPackedLookVersionByte] = kPackedLookVersion;
  return packed;
}

}  // namespace lonems::game::character
