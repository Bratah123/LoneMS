#ifndef LONEMS_GAME_CONSTANTS_JOB_LUMINOUS_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_LUMINOUS_CONSTANTS_H_

#include <chrono>
#include <cstdint>

namespace lonems::game::constants {

// CUILarkness::SetGauge 0x104B140 divides each gauge by 10000
inline constexpr int32_t kMaxLarknessGauge = 10000;
// CUILarkness::Draw 0x104E850 draws five stack icons per side
inline constexpr int32_t kMaxLarknessStack = 5;
// is_larkness_multiple 0xC74510 requires a nonzero Larkness n
inline constexpr int32_t kLarknessModeValue = 1;
// CUser::Update 0x1471270 sends CP 384 while BlessOfDarkness n is below 3
inline constexpr int32_t kMaxBlessOfDarkness = 3;
// TEMPORARY_STAT 0xD6FFF0 draws the remaining Shadow Shell blocks
inline constexpr int32_t kShadowShellBlocks = 3;
// A Ray of Redemption CP 229 heals only this soon after its accepted CP 107
inline constexpr std::chrono::milliseconds kRayOfRedemptionHealWindow{1000};
inline constexpr std::chrono::milliseconds kOrbIntervalSlack{200};
inline constexpr std::chrono::milliseconds kLuminousBattleWindow{6000};
inline constexpr int32_t kLuminousStartFieldId = 927020080;
inline constexpr int32_t kLuminousSealFieldId = 927020071;
inline constexpr uint16_t kLuminousRouteKey = 25505;
inline constexpr uint16_t kLarknessQuestEx = 25502;
inline constexpr int32_t kLuminousRouteDark = 1;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_LUMINOUS_CONSTANTS_H_
