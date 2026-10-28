#ifndef LONEMS_GAME_CONSTANTS_SKILL_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_SKILL_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// Regen heals n HP this often (String.wz Recovery: 24 HP in 30 s at x 4)
inline constexpr std::chrono::seconds kRegenHealInterval{5};
// Entries one indie stat keeps, so a full LP 45 stays far below 0xFFFF bytes
inline constexpr size_t kMaxIndieTempStatEntries = 32;

// How far past a party skill's lt / rb a member may stand, since the
// caster's and the member's server positions lag behind their clients
inline constexpr int32_t kPartySkillRangeSlackX = 150;
inline constexpr int32_t kPartySkillRangeSlackY = 100;
// The most stats one party skill hands to each member
inline constexpr size_t kMaxPartySkillStats = 16;

// A CP 145 counts only this soon after the attack it follows
inline constexpr std::chrono::milliseconds kFinalAttackRequestWindow{1000};
// A longer LP 672 delay is cut to this, so a grant never waits long
inline constexpr std::chrono::milliseconds kMaxFinalAttackDelay{2000};
// A granted final attack may arrive this long after the client fires it
inline constexpr std::chrono::milliseconds kFinalAttackGrantSlack{2000};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_SKILL_CONSTANTS_H_
