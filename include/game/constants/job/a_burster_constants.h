#ifndef LONEMS_GAME_CONSTANTS_JOB_A_BURSTER_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_A_BURSTER_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

#include "game/skill/skill_id.h"

namespace lonems::game::constants {

// Quest.wz Check.img 25835 lvmin and the class's GrowHelp start
inline constexpr int16_t kAngelicBusterStartLevel = 10;
// Check.img 25835 / 25829 job 6500, the first job the class plays as
inline constexpr int16_t kAngelicBusterStartJob = 6500;
// Map.wz 400000000 Pantheon, where 25835 starts
inline constexpr uint32_t kAngelicBusterStartFieldId = 400000000;
// Item.wz Pink Soul Ring, the 6500 secondary 25825 swaps for 1352602
inline constexpr int32_t kAngelicBusterStartRing = 1352601;
// Skill.wz 6001.img skills the class can press from its first field
inline constexpr auto kAngelicBusterCreationSkills =
    std::to_array<skill::SkillId>({
        skill::SkillId::kABursterJrSoulBuster,
        skill::SkillId::kABursterJrGrapplingHeart,
        skill::SkillId::kABursterJrDayDreamer,
        skill::SkillId::kABursterJrHyperCoordinate,
        skill::SkillId::kABursterJrDressUp,
    });

// Eskalade lives in the Soul Ring: no Npc.wz entry and no field life
inline constexpr int32_t kEskaladeNpc = 3000018;

// Quest.wz 25837 Challenge: Recharge! counts recharges in QR 25838
inline constexpr uint16_t kRechargeChallengeQuest = 25837;
inline constexpr uint16_t kRechargeChallengeRecord = 25838;
// Check.img 25837 end infoex 25838 value 5
inline constexpr int32_t kRechargeChallengeCount = 5;

// DoDressChangeSkill undresses once a second, a skill key then dresses
inline constexpr std::chrono::milliseconds kDressChangeWindow{750};

// Affinity Heart IV's text: a 50 % chance of its damage on a recharge
inline constexpr int32_t kAffinityHeartIvDamageProp = 50;
// Affinity Heart IV's text: its damage lasts 5 seconds
inline constexpr int32_t kAffinityHeartIvDamageSeconds = 5;

// CMob::IsSetExposion 0xAA7EB0: Explosion n > 0 is a mark the press detonates
inline constexpr int32_t kLovelyStingMarkCount = 1;
// DoActiveSkill 0x154B2B0 lines 1149 / 1151: Lovely Sting's CP 655 skill
inline constexpr int32_t kLovelyStingExplosionStartSkill = 0;

// Power Transfer's cast: the shield starts holding 1 HP of absorption
inline constexpr int32_t kPowerTransferStartGauge = 1;

// How far past the rect a mob DoActiveSkill_ForceAtomCreate found may move
inline constexpr int32_t kSoulSeekerTargetSlack = 100;
// FORCE_ATOM_INFO nInc: the forceAtom/3 and /4 atom child the orb draws
inline constexpr int32_t kSoulSeekerInc = 1;
// Effect.wz forceAtom/3 and /4 info: the impacts the server picks from
inline constexpr int32_t kSoulSeekerFirstImpactMin = 35;
inline constexpr int32_t kSoulSeekerFirstImpactMax = 50;
inline constexpr int32_t kSoulSeekerSecondImpactMin = 5;
inline constexpr int32_t kSoulSeekerSecondImpactMax = 7;
// CForceAtom::SetDirection2 0x8A3110 flies a type 3 at CForceAtom+52
inline constexpr int32_t kSoulSeekerCastSpeed = 20;
// SetDirection2 steers by CForceAtom+56. The WZ 5-7 orbits the mob
inline constexpr int32_t kSoulSeekerCastSteer = 40;
// FORCE_ATOM_INFO nAngle, nStartDelay and ptStart, which no trace saw set
inline constexpr int32_t kUnknownSoulSeekerAngle = 0;
inline constexpr int32_t kUnknownSoulSeekerStartDelay = 0;
inline constexpr int32_t kUnknownSoulSeekerStartX = 0;
inline constexpr int32_t kUnknownSoulSeekerStartY = 0;
// CForceAtom+228, which only a type 17 atom reads
inline constexpr int32_t kSoulSeekerMaxHitCount = 1;
// The most orbs one cast or proc sends, Skill.wz bulletCount is 2
inline constexpr size_t kMaxSoulSeekerOrbs = 8;
// The 65111100 SkillValues slot: the recreations its last cast has left
inline constexpr size_t kSoulSeekerRecreationsValue = 0;

// MobStat Lifting n: Shining Star Burst's damage branch tests it above 0
inline constexpr int32_t kHeavenlyCrashLiftingActive = 1;

// How long after an accepted Trinity hit the next one is accepted
inline constexpr std::chrono::milliseconds kTrinityFollowUpWindow{3000};
// DecodeForLocal 0x46922D u8 -> SecondaryStat mTrinity, which no code reads
inline constexpr size_t kTrinityStacksExtra = 0;
// CTS SoulExalt n: SetOffStateForTrinity 0x1682470 tests it for nonzero
inline constexpr int32_t kPrettyExaltationActive = 1;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_A_BURSTER_CONSTANTS_H_
