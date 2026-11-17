#ifndef LONEMS_GAME_CONSTANTS_JOB_ARAN_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_ARAN_CONSTANTS_H_

#include <chrono>
#include <cstdint>

namespace lonems::game::constants {

// The highest combo the server grants. The client has no cap
inline constexpr int32_t kMaxAranCombo = 30000;
// How much earlier than its interval a CP 383 or Boss Reverse tick may come
inline constexpr std::chrono::milliseconds kComboTickSlack{200};
// Damaging lines waiting for their CP 382, one full attack of 15 x 15
inline constexpr int64_t kMaxComboHitCredits = 225;
// DecodeForLocal reads ComboAbilityBuff n as a u16, kept non-negative
inline constexpr int32_t kComboAbilityBuffMaxValue = 32767;
// Every ComboAbilityBuff reader takes min(x, n / 10) stacks (0xD0BBFD)
inline constexpr int32_t kComboAbilityComboPerStack = 10;
// Combo Drain's text: one attack heals at most 20% of max HP
inline constexpr int64_t kComboDrainCapPercent = 20;
// How long after an accepted Beyond Blade hit the next one is accepted
inline constexpr std::chrono::milliseconds kBeyondBladeFollowUpWindow{3000};
// Combo Up's text: Combo Recharge adds twice its combo
inline constexpr int32_t kComboRechargeComboUpRate = 2;
// The LP 607 combo after Unlimited Combo ends at 0, which DecCombo clears
inline constexpr int32_t kUnlimitedComboEndCombo = 1;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_ARAN_CONSTANTS_H_
