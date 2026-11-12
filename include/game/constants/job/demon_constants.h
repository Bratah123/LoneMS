#ifndef LONEMS_GAME_CONSTANTS_JOB_DEMON_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_DEMON_CONSTANTS_H_

#include <chrono>
#include <cstdint>

namespace lonems::game::constants {

// The Max DF a demon has before its shield and hypers
inline constexpr int32_t kDemonSlayerBaseMaxFury = 100;
// The DF one fury orb gives before 3112
inline constexpr int32_t kFuryOrbValueJob = 2;
// The DF one fury orb gives at 3112
inline constexpr int32_t kFuryOrbValueJob4 = 3;
// Effect.wz forceAtom/0 atom child of an orb before 3112
inline constexpr int32_t kFuryOrbIncJob = 2;
// Effect.wz forceAtom/0 atom child of an orb at 3112
inline constexpr int32_t kFuryOrbIncJob4 = 4;
// Effect.wz forceAtom/0 atom child of a boss orb before 3112
inline constexpr int32_t kFuryOrbIncBoss = 6;
// Effect.wz forceAtom/0 atom child of a boss orb at 3112
inline constexpr int32_t kFuryOrbIncBoss4 = 10;
// The first impact speed an orb is rolled in
inline constexpr int32_t kFuryOrbFirstImpactMin = 29;
inline constexpr int32_t kFuryOrbFirstImpactMax = 59;
// The second impact speed of an orb
inline constexpr int32_t kFuryOrbSecondImpact = 5;
// The launch angle an orb is rolled in
inline constexpr int32_t kFuryOrbAngleMin = 30;
inline constexpr int32_t kFuryOrbAngleMax = 69;
// How long an orb waits at its mob before it flies, in ms
inline constexpr int32_t kFuryOrbStartDelay = 50;
// Max Fury's text: it recovers its y Fury every 4 seconds
inline constexpr std::chrono::milliseconds kMaxFuryInterval{4000};
// How long after a Demon Lash hit the next hit of the chain is accepted
inline constexpr std::chrono::milliseconds kDemonLashFollowUpWindow{3000};
// How long after its paid CP 229 the Chaos Lock hit is accepted for free
inline constexpr std::chrono::milliseconds kChaosLockHitWindow{3000};
// How long after Infernal Concussion its follow-up 31121010 is accepted
inline constexpr std::chrono::milliseconds kInfernalConcussionFollowUpWindow{
    3000};
// The client's +/- 300 mob search around the user before the skill's rect
inline constexpr int32_t kChaosLockSearchReach = 300;
// Vengeance's text: a reflect deals at most half of an enemy's HP
inline constexpr int64_t kVengeanceReflectCapDivisor = 2;
// Leech Aura's text: one attack heals at most 50% of max HP
inline constexpr int64_t kLeechAuraCapPercent = 50;
// How long a boss resists another Binding Darkness
inline constexpr std::chrono::seconds kBindingDarknessBossResist{90};
// The most DevilCry stacks Demon Cry builds, its text's 4
inline constexpr int32_t kDevilCryMaxStacks = 4;
// 0x14C19A3 counts DevilCry 15 s past tDevilCry, the text's buff time
inline constexpr std::chrono::milliseconds kDevilCryWindow{15000};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_DEMON_CONSTANTS_H_
