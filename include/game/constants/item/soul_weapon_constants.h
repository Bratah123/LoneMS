#ifndef LONEMS_GAME_CONSTANTS_ITEM_SOUL_WEAPON_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_ITEM_SOUL_WEAPON_CONSTANTS_H_

#include <chrono>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

// CDropPool::OnDropLeaveField 0x6F1FF6: this drop plays MobSoulAbsorb
inline constexpr int32_t kSoulOrbItemId = 4'001'536;
// The gauge one soul orb adds, so 20 kills fill a 1000 gauge
inline constexpr int32_t kSoulMpPerOrb = 50;
// DecodeForLocal 0x468F26 x -> timeGetTime() + x, the readied effect's wait
inline constexpr int32_t kFullSoulMpEffectDelayMs = 0;
// CWvsContext::SendWeaponTempItemOptionRequest 0x1678BF0 CanSendExclRequest
inline constexpr auto kWeaponTempItemOptionRequestInterval =
    std::chrono::milliseconds(500);
// CWvsContext::SendSoulEffectStateRequest 0x167BA30 CanSendExclRequest(500)
inline constexpr auto kSoulEffectRequestInterval =
    std::chrono::milliseconds(500);
// CUserLocal::ValidateSkillBonus 0x14CF8F0: the soul collection's QuestEx
inline constexpr uint16_t kSoulSkillQuest = 26'467;
inline constexpr std::string_view kSoulSkillKey = "skillid";
inline constexpr std::string_view kSoulSkillSecondKey = "skillidH";
// The skillidH value of a page with no soulSkillH, which atol reads as none
inline constexpr std::string_view kNoSecondSoulSkill = "0";
// ShowItemSkillOptionUpgradeEffect 0x145E570 u8: a soul never destroys
inline constexpr bool kSoulUpgradeDestroysWeapon = false;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_ITEM_SOUL_WEAPON_CONSTANTS_H_
