#ifndef LONEMS_GAME_ANDROID_ANDROID_H_
#define LONEMS_GAME_ANDROID_ANDROID_H_

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

#include "game/android/android_info.h"
#include "game/character/cosmetic/cosmetic.h"
#include "game/companion/companion.h"
#include "game/constants/companion/android_constants.h"
#include "util/rng.h"

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::game::item {
struct ItemSlotEquip;
}  // namespace lonems::game::item

namespace lonems::wz {
struct AndroidTemplate;
}  // namespace lonems::wz

namespace lonems::game::android {

using CostumeIds = std::array<int32_t, constants::kAndroidCostumeCount>;

// The android a user shows (the client's CAndroid). The look stays on the item
struct Android {
  // The -53 item it shows, to tell a swap from a costume change
  int64_t item_sn = 0;
  companion::Companion place;
  std::chrono::steady_clock::time_point last_emotion;
  std::chrono::steady_clock::time_point last_action;
};

// The worn android LP 502 may draw: the -53 item, its heart and its template
struct ShownAndroid {
  int64_t item_sn = 0;
  const item::ItemSlotEquip* equip = nullptr;
  const wz::AndroidTemplate* android_template = nullptr;
};

// The android item at normal -53, nullptr when none
[[nodiscard]] const item::ItemSlotEquip* FindWornAndroid(
    const character::CharacterData& character);
// An android at -53 with a paired heart at -54 and a loaded template
[[nodiscard]] std::optional<ShownAndroid> FindShownAndroid(
    const character::CharacterData& character);
// An android at -53 without a paired heart at -54 (message 20)
[[nodiscard]] bool NeedsMachineHeart(const character::CharacterData& character);
// Character.wz info/android of an android item, 0 when it has none
[[nodiscard]] uint8_t GetAndroidTemplateId(int32_t item_id);
// The ids at NonBP 1200 to 1206 in wire order, 0 for an empty slot
[[nodiscard]] CostumeIds GetCostumeIds(
    const character::CharacterData& character);

// A new android's look: one of each Etc.wz costume list, the default name
[[nodiscard]] AndroidInfo RollAndroidInfo(
    const wz::AndroidTemplate& android_template, util::Rng& rng);

// SendConsumeCashItemUseRequest 0x16B4700 type 90 name rules
[[nodiscard]] bool IsAndroidName(std::string_view name,
                                 const AndroidInfo& current);
// get_cashslot_item_type 0x55A1D0 case 570, consume cash type 90
[[nodiscard]] constexpr bool IsAndroidNameItem(const int32_t item_id) {
  return item_id / 10000 == 570;
}
[[nodiscard]] constexpr bool IsAndroidHairCouponItem(const int32_t item_id) {
  return item_id / 1000 == constants::kAndroidMaleHairCouponGroup ||
         item_id / 1000 == constants::kAndroidFemaleHairCouponGroup;
}
// SendConsumeHairItemUseRequest 0x1692F8B: the template gender a coupon fits
[[nodiscard]] constexpr uint8_t GetHairCouponGender(const int32_t item_id) {
  return item_id / 1000 == constants::kAndroidFemaleHairCouponGroup ? 1 : 0;
}

// Takes a skin index or a full face or hair id. False for no real look
[[nodiscard]] bool SetAndroidLook(AndroidInfo& info, character::LookKind kind,
                                  int32_t id);
// Whether the template's Etc.wz costume lists offer the look
[[nodiscard]] bool IsTemplateLook(const wz::AndroidTemplate& android_template,
                                  character::LookKind kind, int32_t id);
// A skin index or a full face or hair id
[[nodiscard]] int32_t GetLookId(const AndroidInfo& info,
                                character::LookKind kind);

}  // namespace lonems::game::android

#endif  // LONEMS_GAME_ANDROID_ANDROID_H_
