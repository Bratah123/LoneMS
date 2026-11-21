#ifndef LONEMS_GAME_CONSTANTS_SKILL_COMBAT_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_SKILL_COMBAT_CONSTANTS_H_

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// Weapon attack a character with no PAD or MAD on its equips still hits with
inline constexpr int32_t kProvisionalBareHandAttack = 20;

// Covers the weapon, critical, boss, element and final damage multipliers
inline constexpr int64_t kProvisionalDamageHeadroom = 10;

// A Demon Avenger's max HP counts as this many points of its primary stat
inline constexpr int64_t kDavengerHpPerStatNumerator = 2;
inline constexpr int64_t kDavengerHpPerStatDenominator = 7;

// A damage line is an i32 on the wire
inline constexpr int64_t kMaxDamageLine = 2'147'483'647;

// Headroom over a mob attack's damage key for the client's random spread
inline constexpr int64_t kMobDamageHeadroom = 2;
// A mob with no attack damage key still hurts at least this much per level
inline constexpr int64_t kMobDamagePerLevel = 30;

// A target farther than this plus the skill's range is out of reach
inline constexpr int32_t kAttackRangeX = 800;
inline constexpr int32_t kAttackRangeY = 400;
// How far past a chain hop's rect a target's position may lie
inline constexpr int32_t kChainHopSlack = 100;

// A mob farther than this from the user cannot have hit it
inline constexpr int32_t kHitRangeX = 1000;
inline constexpr int32_t kHitRangeY = 500;

// The standing avatar around its foot point. The client reads its frame's rect
inline constexpr int32_t kUserBodyHalfWidth = 22;
inline constexpr int32_t kUserBodyHeight = 65;

// A CP 421 position this far from the server's is ignored for the server's
inline constexpr int32_t kMobZonePositionSlackX = 150;
inline constexpr int32_t kMobZonePositionSlackY = 100;
// How far an attack's target position may trail the server's mob position
inline constexpr int32_t kAttackTargetDriftX = 150;
inline constexpr int32_t kAttackTargetDriftY = 100;

// One mob remembers at most this many attackers for the EXP share
inline constexpr size_t kMaxDamageLogEntries = 32;

// A keydown attack packet arrives at most this often during a hold
inline constexpr std::chrono::milliseconds kMinKeydownAttackInterval{90};
// Jitter a hold with a client interval may send its attacks early by
inline constexpr std::chrono::milliseconds kKeydownAttackSlack{300};
// A hold with no attack or end request for this long is over
inline constexpr std::chrono::seconds kKeydownHoldTimeout{30};
// OnKeyDownSkillEnd 0x1503BB0 sends the end attack right beside CP 927 and 230
inline constexpr std::chrono::milliseconds kKeydownEndAttackWindow{500};

// A repeat skill with no Skill.wz subTime attacks at most this often
inline constexpr std::chrono::milliseconds kMinRepeatAttackInterval{90};
// Network jitter a repeat skill's attacks may arrive early or late by
inline constexpr std::chrono::seconds kRepeatAttackSlack{1};
// The longest super nova effect (4221052, 1170 ms of Skill.wz frames). A
// repeat opened by its cast starts attacking after it
inline constexpr std::chrono::milliseconds kRepeatCastEffectDelay{1170};
// How long after the server ends a temporary stat an attack may still count
// it, since the client sent that attack before LP 46 reached it
inline constexpr std::chrono::seconds kAttackCountGrace{1};

// HP a character has after the death return to town
inline constexpr int32_t kDeathReturnHp = 50;
// Percent of the EXP its level needs that a character loses on death
inline constexpr int64_t kDeathExpLossPercent = 10;

// Remote packets relayed for one user at once, then at the rate below
inline constexpr int32_t kRemoteRelayBurst = 10;
inline constexpr int32_t kRemoteRelaysPerSecond = 20;
// Field population past which non-essential cosmetic relays scale down as 1/N
inline constexpr size_t kRemoteRelayDensityPivot = 25;
inline constexpr int32_t kMinRemoteRelayBurst = 2;
inline constexpr int32_t kMinRemoteRelaysPerSecond = 2;
inline constexpr std::chrono::milliseconds kKeydownSteeringStep{30};
inline constexpr std::chrono::milliseconds kKeydownSteeringBurst{600};

[[nodiscard]] constexpr int32_t EffectiveRemoteRelaysPerSecond(
    const size_t field_users) noexcept {
  if (field_users <= kRemoteRelayDensityPivot) {
    return kRemoteRelaysPerSecond;
  }
  const size_t scaled = static_cast<size_t>(kRemoteRelaysPerSecond) *
                        kRemoteRelayDensityPivot / field_users;
  return std::clamp<int32_t>(static_cast<int32_t>(scaled),
                             kMinRemoteRelaysPerSecond, kRemoteRelaysPerSecond);
}

[[nodiscard]] constexpr int32_t EffectiveRemoteRelayBurst(
    const size_t field_users) noexcept {
  if (field_users <= kRemoteRelayDensityPivot) {
    return kRemoteRelayBurst;
  }
  const size_t scaled = static_cast<size_t>(kRemoteRelayBurst) *
                        kRemoteRelayDensityPivot / field_users;
  return std::clamp<int32_t>(static_cast<int32_t>(scaled), kMinRemoteRelayBurst,
                             kRemoteRelayBurst);
}

// How far a damage resync search looks behind and ahead, in 11-draw blocks
inline constexpr size_t kDamageReplayBehindBlocks = 32;
inline constexpr size_t kDamageReplayAheadBlocks = 64;
// Positions one search keeps for the next attack to confirm
inline constexpr size_t kMaxDamageReplayCandidates = 16;
// Other client states one attack is replayed against after the base
inline constexpr size_t kMaxReplayVariants = 32;
inline constexpr size_t kMaxFreshMobStatuses = 32;
inline constexpr auto kFreshMobStatusWindow = std::chrono::seconds(3);
// Replay variants that rebuild the attacker from earlier temporary stats
inline constexpr size_t kMaxTemporaryReplayVariants = 3;
// How long an unacknowledged LP 45 / 46 keeps its earlier state for the replay
inline constexpr std::chrono::milliseconds kTemporaryBeforeLifetime{2000};
// How long the mob a GuidedBullet marked before is offered to the replay
inline constexpr std::chrono::milliseconds kGuidedBulletStepWindow{1500};
// A user's stream is searched at most this often
inline constexpr std::chrono::milliseconds kDamageReplaySearchInterval{500};
// Mismatched attacks in a row after which the stream counts as lost
inline constexpr int32_t kDamageReplayLostAfter = 4;
// Matches in a row a lost stream needs before its lines are trusted again
inline constexpr int32_t kDamageReplayConfirmations = 2;
// A user's damage replay logs at most one line this often
inline constexpr std::chrono::seconds kDamageReplayLogInterval{1};
// A user sees at most one damage mismatch chat line this often
inline constexpr std::chrono::seconds kDamageMismatchNoticeInterval{1};
// A user sees at most one combat notice chat line of each kind this often
inline constexpr std::chrono::seconds kCombatNoticeInterval{1};
// CalcDamage +0x40 randoms a CP 111 rand search may skip, 512 hits of 8
inline constexpr size_t kMobHitSearchRandoms = 4096;
// +0x104 randoms ahead a hit above the formula's damage is searched
inline constexpr size_t kMobDamageSearchRandoms = 16;
// SetTrueDamaged 0x150E1A0 doubles a Zero's fixDamR hit in this CField +856
inline constexpr int32_t kZeroFixDamRFieldType = 75;
// Users one mob's damage sharing zone tracks. LP 794 / 795 send a u8 count
inline constexpr size_t kMaxDamageSharingUsers = 32;
// A viewer's zone starts at the relayed CP 641, so CP 660 may come this late
inline constexpr std::chrono::milliseconds kDamageShareReportGrace{1000};
// DamageShareInfoUpdate 0xAB7E20 reports at most every 300 ms, less jitter
inline constexpr std::chrono::milliseconds kMinDamageShareReportInterval{250};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_SKILL_COMBAT_CONSTANTS_H_
