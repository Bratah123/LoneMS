#ifndef LONEMS_GAME_CONSTANTS_JOB_PHANTOM_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_PHANTOM_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

// The airship's Forecastle, where a new Phantom starts its tutorial
inline constexpr int32_t kPhantomStartFieldId = 915000000;
// How long after its LP 53 list a CP 396 may steal from that target
inline constexpr std::chrono::seconds kStealListTicketWindow{60};
// get_steal_memory_slot_count 0x6ACAF0: slots for job levels 1-4
inline constexpr std::array<int32_t, 4> kStealMemorySlotCounts = {4, 4, 3, 2};
// The highest job level a steal memory row exists for
inline constexpr int32_t kMaxStealJobLevel = 4;
// The most stealable skills one LP 53 lists
inline constexpr size_t kMaxStealListSkills = 64;
// OnIncJudgementStackResponse 0x14C4970 casts Judgment Draw at a full 20
inline constexpr int32_t kMaxDeckCount = 20;
// The same with 20031210 learned and CanUpGradeJudgementUse 0x149AF30
inline constexpr int32_t kMaxUpgradedDeckCount = 40;

// CWvsContext::GetJudgementType 0x165D1A0 reads Judgement n, the drawn card
enum class JudgementCard : int32_t {
  kDestin = 1,
  kMalheur = 2,
  kEndurance = 3,
  kDrain = 4,
};
// Its text names Destin and Malheur as the cards 20031209 draws
inline constexpr int32_t kJudgmentDrawCardCount = 2;
// 20031210's text names four cards, so the fifth affected child never shows
inline constexpr int32_t kUpgradedJudgmentDrawCardCount = 4;
// The drawn card's art: Skill/<root>.img/skill/<skill>/affected/<card - 1>
inline constexpr std::string_view kDrawnCardPathFormat =
    "Skill/{}.img/skill/{}/affected/{}";
// Room for the longest drawn card path
inline constexpr size_t kDrawnCardPathCapacity = 64;
// A skill id over this is its Skill.wz image, 20031210 -> 2003
inline constexpr int32_t kSkillRootDivisor = 10000;
// DecodeForLocal 0x469178 u32 -> SecondaryStat, Judgement's card value
inline constexpr size_t kJudgementValueExtra = 0;
// SetDamaged 0x150B2D0 adds Judgement extra 0 / 100 to TER for Endurance
inline constexpr int32_t kJudgementResistanceScale = 100;
// CalcDamage and SetDamaged read 24121054's v and x only while n is 1
inline constexpr int32_t kFinalJudgementActive = 1;
// Never encoded: 24121054 w, the drop rate the server adds while it holds
inline constexpr size_t kFinalJudgementDropExtra = 0;
// Never encoded: 24121054 z, the percent of damage the server heals
inline constexpr size_t kFinalJudgementDrainExtra = 1;
// The most of max HP, in percent, one attack's Judgement drain heals
inline constexpr int32_t kJudgementDrainCapPercent = 10;

// CForceAtomMan::CreateForceAtom 0x8ADE50 nInc 1 -> forceAtom/1 atom/0
inline constexpr int32_t kCarteBlancheInc = 1;
// nInc 2 -> forceAtom/1 atom/1, the Carte Noir card
inline constexpr int32_t kCarteNoirInc = 2;
// nFirstImpact -> CForceAtom+0x34, the launch speed of every card
inline constexpr int32_t kCarteFirstImpact = 20;
// nSecondImpact -> CForceAtom+0x38, a Blanche card's pull to its mob
inline constexpr int32_t kCarteBlancheSecondImpact = 40;
// nSecondImpact -> CForceAtom+0x38, a Noir card's pull to its mob
inline constexpr int32_t kCarteNoirSecondImpact = 35;
// nAngle, degrees from up: 270 flies at the mob, so cards leave near it
inline constexpr int32_t kCarteAngleMin = 295;
// The widest nAngle a card leaves at
inline constexpr int32_t kCarteAngleMax = 324;
// nStartDelay -> CForceAtom+0xAC, a card from a critical flies at once
inline constexpr int32_t kCarteStartDelay = 0;
// The nStartDelay ms between two of Judgment Draw's cards
inline constexpr int32_t kJudgmentDrawCardDelayStep = 5;
// ptStart x, the offset from the owner's body rect centre (0x8ADE50)
inline constexpr int32_t kCarteStartX = 0;
// ptStart y, the same offset down
inline constexpr int32_t kCarteStartY = 0;
// nMaxHitCount -> CForceAtom+0xE4, read only by type 17 atoms
inline constexpr int32_t kCarteMaxHitCount = 0;
// How far from the caster Judgment Draw's cards look for their mobs
inline constexpr int32_t kJudgmentDrawCardRange = 450;

// How long after Rapier Wit or Penombre their auto follow-up may come
inline constexpr std::chrono::milliseconds kPhantomAddAttackWindow{3000};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_PHANTOM_CONSTANTS_H_
