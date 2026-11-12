#ifndef LONEMS_GAME_CONSTANTS_JOB_WILD_HUNTER_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_WILD_HUNTER_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// How long after LP 720 the jaguar's CP 503 for that skill is accepted
inline constexpr std::chrono::milliseconds kJaguarSkillTicketWindow{2000};
// How far Call of the Hunter's spot may be from the user, 125 px ahead
inline constexpr int32_t kCallOfTheHunterReach = 200;
// The slack on Capture's skill rect, as for the other skill rects
inline constexpr int32_t kCaptureRectSlack = 40;
// PDamageForPvM 0xD2FAC6 sar eax, 8: JaguarSummoned n >> 8 adds to cd_min
inline constexpr int32_t kJaguarSummonedCritShift = 8;
// GW_WildHunterInfo::GetRidingSkill 0x102D0F0 takes riding types 1 to 9
inline constexpr uint8_t kFirstJaguarRidingType = 1;
inline constexpr uint8_t kLastJaguarRidingType = 9;
// GW_WildHunterInfo adwCapturedMob[5]
inline constexpr size_t kCapturedMobSlots = 5;
// CUIJaguarManagement::OnCreate 0x102EDA0 QuestEx record of owned jaguars
inline constexpr uint16_t kOwnedJaguarQuest = 23008;
// The Tamable Jaguars 9304000 + riding type - 1 (is_not_capturable_mob)
inline constexpr int32_t kFirstJaguarMob = 9304000;
inline constexpr int32_t kLastJaguarMob = 9304008;
// set_wildhunter_jaguar_passive 0xD06AC0 masks the count with 0x7F
inline constexpr int32_t kMaxJaguarCount = 0x7F;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_WILD_HUNTER_CONSTANTS_H_
