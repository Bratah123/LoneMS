#include "game/character/cosmetic/cosmetic.h"

#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <utility>

#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::game::character {

namespace {

constexpr int32_t kLookKindDivisor = 10000;
constexpr int32_t kFaceLookKind = 2;
constexpr int32_t kHairLookKind = 3;
// The client's character skin is Character.wz body 2000 + skin
constexpr int32_t kSkinBodyItemBase = 2000;
// AvatarLook face and hair item ranges (id / 10000 is 2 and 3 to 4)
constexpr int32_t kFaceFirst = 20000;
constexpr int32_t kFaceLast = 29999;
constexpr int32_t kHairFirst = 30000;
constexpr int32_t kHairLast = 49999;
// A hair id's last digit is its colour
constexpr int32_t kHairColorDivisor = 10;

bool CharacterImageExists(const std::string& path) {
  const wz::WzPackage* character_wz =
      wz::GameData::Get().package("Character.wz");
  return character_wz != nullptr && character_wz->root().Resolve(path).valid();
}

}  // namespace

LookKind LookKindOf(const int32_t id) {
  switch (id / kLookKindDivisor) {
    case kFaceLookKind:
      return LookKind::kFace;
    case kHairLookKind:
      return LookKind::kHair;
    default:
      return LookKind::kSkin;
  }
}

bool IsValidLook(const LookKind kind, const int32_t id) {
  switch (kind) {
    case LookKind::kSkin:
      return std::in_range<uint8_t>(id) &&
             CharacterImageExists(
                 std::format("{:08}.img", kSkinBodyItemBase + id));
    case LookKind::kFace:
      return id >= kFaceFirst && id <= kFaceLast &&
             CharacterImageExists(std::format("Face/{:08}.img", id));
    case LookKind::kHair:
      return id >= kHairFirst && id <= kHairLast &&
             CharacterImageExists(std::format("Hair/{:08}.img", id));
  }
  return false;
}

int32_t ShownAvatarCandidate(const std::span<const int32_t> candidates,
                             const size_t index, const int32_t current_hair) {
  const int32_t chosen = candidates[index];
  const int32_t first = candidates.front();
  if (first / kLookKindDivisor != kHairLookKind ||
      first / kHairColorDivisor == current_hair / kHairColorDivisor) {
    return chosen;
  }
  return current_hair % kHairColorDivisor +
         kHairColorDivisor * (chosen / kHairColorDivisor);
}

int32_t ShownRecoloredCandidate(const std::span<const int32_t> candidates,
                                const size_t index,
                                const int32_t current_hair) {
  const int32_t chosen = candidates[index];
  if (candidates.front() / kLookKindDivisor != kHairLookKind) {
    return chosen;
  }
  return current_hair % kHairColorDivisor +
         kHairColorDivisor * (chosen / kHairColorDivisor);
}

}  // namespace lonems::game::character
