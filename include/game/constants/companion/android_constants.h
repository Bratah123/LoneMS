#ifndef LONEMS_GAME_CONSTANTS_COMPANION_ANDROID_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_COMPANION_ANDROID_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "game/constants/companion/companion_constants.h"

namespace lonems::game::constants {

// AvatarLook::LoadForAndroid 0x6B9DB0: seven ids, NonBP 1200 + wire index
inline constexpr int16_t kAndroidCostumeFirst = 1200;
inline constexpr size_t kAndroidCostumeCount = 7;

// AndroidInfo::SetAndroidInfo 0x6BEB30 stores hair - 30000, face - 20000
inline constexpr int32_t kAndroidHairBase = 30000;
inline constexpr int32_t kAndroidFaceBase = 20000;
// Etc.wz Android costume/skin values are 2000 + the AvatarLook +13 skin index
inline constexpr int32_t kAndroidSkinBase = 2000;

// CAndroid::OnModified 0x4D3780: mask 0 carries the AndroidInfo instead
inline constexpr uint8_t kAndroidModifiedLook = 0;
// CAndroid::OnModified 0x4D3780 bits 0-6, one u32 costume id per set bit
inline constexpr uint8_t kAndroidModifiedAllItems = 0x7F;

// CAndroidTemplate::ConvertActionSetNumber 0x4D5D00
enum class AndroidActionSet : uint8_t {
  kHello = 0,
  kLevelUp = 1,
  kDead = 2,
  kBye = 3,
  kJob = 4,
  kAlert = 5,
};

// CUserLocal::SetDamaged 0x150CBE8 sends CRand32 % 100 as the variant roll
inline constexpr uint8_t kAndroidActionRandomRange = 100;

// CAndroid::SetEmotion 0x4D1618 keeps only emotions 0 to 44
inline constexpr int32_t kMaxAndroidEmotion = 44;
// CUIStatusBar::OnKey 0x12FEDCD always sends duration -1
inline constexpr int32_t kAndroidEmotionDefaultDuration = -1;

// CAndroid::OnOpenShop 0x4CDB0A sends CP 448 only for these templates
inline constexpr std::array<uint8_t, 4> kAndroidShopTemplates = {100, 101, 107,
                                                                 110};

// SetUtilDlgEx_INPUT_STR in 0x16B4700 takes 4 to 12 bytes, KMST sName[13]
inline constexpr size_t kAndroidNameMinBytes = 4;
inline constexpr size_t kAndroidNameMaxBytes = 12;
// StringPool 12669, the name the coupon treats as unnamed
inline constexpr std::string_view kDefaultAndroidName = "Android";

// SendConsumeHairItemUseRequest 0x1692DB5: Consume 2544xxx male, 2545xxx female
inline constexpr int32_t kAndroidMaleHairCouponGroup = 2544;
inline constexpr int32_t kAndroidFemaleHairCouponGroup = 2545;
// SendConsumeHairItemUseRequest 0x1693015 keeps the hair id's last digit
inline constexpr int32_t kAndroidHairColorDivisor = 10;

// An android path may end this far from its owner's server position
inline constexpr int32_t kAndroidMaxOwnerDistanceX =
    kCompanionMaxOwnerDistanceX;
inline constexpr int32_t kAndroidMaxOwnerDistanceY =
    kCompanionMaxOwnerDistanceY;

// The client sends an emotion at most every 2000 ms, with room for jitter
inline constexpr std::chrono::milliseconds kAndroidEmotionMinInterval{1500};
// The client sends an alert per hit taken, hits come this often at most
inline constexpr std::chrono::milliseconds kAndroidActionMinInterval{300};

// Luna's potion shop in Henesys, the shop a shop android opens
inline constexpr int32_t kAndroidShopId = 1011100;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_COMPANION_ANDROID_CONSTANTS_H_
