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
// Erased temporary stat entries kept for the attack count grace
inline constexpr size_t kRecentlyEndedTemporaryStats = 16;

// How far past a party skill's lt / rb a member may stand, since the
// caster's and the member's server positions lag behind their clients
inline constexpr int32_t kPartySkillRangeSlackX = 150;
inline constexpr int32_t kPartySkillRangeSlackY = 100;
// The most stats one party skill hands to each member
inline constexpr size_t kMaxPartySkillStats = 16;

// Zone mobs one MobZoneState set holds, so LP 45 stays small
inline constexpr size_t kMaxMobZoneStateMobs = 16;
// MobZoneState n while the set holds a mob. No client code reads r or t
inline constexpr int32_t kMobZoneStateOn = 1;
// MobZoneState t: it lasts until the user leaves the zone or the field
inline constexpr int32_t kMobZoneStateDurationMs = 2'000'000'000;
// StopForceAtom angles kept, the Tempest Blades bulletCount maximum
inline constexpr size_t kMaxStopForceAtomAngles = 5;

// A CP 145 counts only this soon after the attack it follows
inline constexpr std::chrono::milliseconds kFinalAttackRequestWindow{1000};
// A longer LP 672 delay is cut to this, so a grant never waits long
inline constexpr std::chrono::milliseconds kMaxFinalAttackDelay{2000};
// A granted final attack may arrive this long after the client fires it
inline constexpr std::chrono::milliseconds kFinalAttackGrantSlack{2000};

// Levels of the account's best character per Blessing of the Fairy level
inline constexpr int32_t kBlessingOfTheFairyLevelStep = 10;
// Levels of the best Cygnus or Mihile per Empress's Blessing level
inline constexpr int32_t kEmpressBlessingLevelStep = 5;
// nPvPModeLevel: is_able_passive_skill_pvp_mode_level 0xC73E20 passes at 2
inline constexpr uint8_t kPvpModeLevel = 2;
// The level of a link skill original the server grants, only presence counts
inline constexpr int32_t kLinkedOriginalSkillLevel = 1;
// The least time between two skill level mismatch logs of one user
inline constexpr std::chrono::seconds kSkillLevelMismatchLogInterval{10};

// Force atoms one user may hold unfired, each good for one attack
inline constexpr size_t kMaxForceAtomPermits = 8;
// How long the attack of a force atom LP 411 issued may take to arrive
inline constexpr std::chrono::seconds kForceAtomPermitTime{3};
// CUserLocal::CMicroBuff entries, one per dodge skill 0x1B095E0 lists
inline constexpr size_t kMaxMicroBuffs = 5;
// How long after LP 642 left the client may still start its micro buff
inline constexpr std::chrono::milliseconds kMicroBuffEndSlack{2000};
// A dodge skill sends LP 642 at least this far apart, its Skill.wz time
inline constexpr std::chrono::seconds kMinDodgeReadyInterval{1};
// The indie term of a toggle with no Skill.wz time, which a recast ends
inline constexpr int32_t kToggleIndieTermMs = 2'000'000'000;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_SKILL_CONSTANTS_H_
