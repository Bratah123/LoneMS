#ifndef LONEMS_GAME_CONSTANTS_JOB_JETT_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_JETT_CONSTANTS_H_

#include <chrono>

namespace lonems::game::constants {

// How long after an accepted parent attack its Jett follow-up is free
inline constexpr std::chrono::milliseconds kJettFollowUpWindow{3000};
// TryDoingDelayedSkill 0x1545AE0 fires 5721065 next frame, the rest is latency
inline constexpr std::chrono::milliseconds kStrikeforceShowdownWindow{2000};
// TryRegisterTeleport's CP 229 paid, its CP 105 follows the blink
inline constexpr std::chrono::milliseconds kVortexJumpAttackWindow{2000};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_JETT_CONSTANTS_H_
