#ifndef LONEMS_GAME_CONSTANTS_JOB_BEAST_TAMER_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_BEAST_TAMER_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

#include "game/skill/skill_id.h"

namespace lonems::game::constants {

// Map.wz 866100000, where a new Beast Tamer starts
inline constexpr uint32_t kBeastTamerStartField = 866100000;
// Quest.wz Check.img: every Beast Tamer quest demands job 11212 from 59000
inline constexpr int16_t kBeastTamerStartJob = 11212;
// The 11000 skills a new Beast Tamer holds at level 1
inline constexpr auto kBeastTamerCreationSkills =
    std::to_array<skill::SkillId>({
        skill::SkillId::kBeastTamerJrModeCancel,
        skill::SkillId::kBeastTamerJrCritterSelect,
        skill::SkillId::kBeastTamerJrGuardianLeap,
        skill::SkillId::kBeastTamerJrHomewardBound,
    });

// An 11000 skill the server levels with the character, with no SP
struct BeastTamerLevelGrant {
  skill::SkillId skill;
  int32_t first_level;
  int32_t base_level;
  int32_t levels_per_skill_level;
  int32_t max_level;
};
// Skill.wz 11000 req/level and texts: Scepter Mastery every 10 from Lv. 30
inline constexpr auto kBeastTamerLevelGrants =
    std::to_array<BeastTamerLevelGrant>({
        {.skill = skill::SkillId::kBeastTamerJrBeastScepterMastery,
         .first_level = 40,
         .base_level = 30,
         .levels_per_skill_level = 10,
         .max_level = 10},
        {.skill = skill::SkillId::kBeastTamerJrMapleGuardian,
         .first_level = 120,
         .base_level = 120,
         .levels_per_skill_level = 1,
         .max_level = 30},
        {.skill = skill::SkillId::kBeastTamerJrBeastlyResolve,
         .first_level = 150,
         .base_level = 150,
         .levels_per_skill_level = 1,
         .max_level = 5},
    });

// How often a Cat-mode caster syncs its party passives onto members
inline constexpr std::chrono::milliseconds kPartyPassiveSyncInterval{1000};
// Purr-Powered's text: its heal every 4 seconds
inline constexpr std::chrono::milliseconds kPurrPoweredInterval{4000};
// Baby leopards one owner keeps alive at once
inline constexpr size_t kMaxBabyLeopards = 2;
// A party's size minus the Regroup caster
inline constexpr size_t kMaxRegroupInvites = 5;
// How long an LP 348 type 2 invite can be accepted
inline constexpr std::chrono::milliseconds kRegroupInviteLife{20000};
// CP 626 flood cap, the client sends on hawk state changes only
inline constexpr int32_t kHawkStateRequestsPerSecond = 10;
// Growth Spurt's EXP multiplier while QR 59342 or 59343 is open
inline constexpr int32_t kGrowthSpurtBonusRate = 2;
// Growth Spurt's text: it starts at level 60
inline constexpr int32_t kGrowthSpurtStartLevel = 60;
// Majestic Trumpet or Thunder Trail areas one caster keeps per skill
inline constexpr size_t kMaxOwnAreaDots = 4;
// OnArriveTarget 0x57F810 +112: the state 3 wait between Defensive Formations
inline constexpr std::chrono::milliseconds kMinDefensiveFormationInterval{1000};
// At most one Blitzkrieg proc per area in this time
inline constexpr std::chrono::milliseconds kBlitzkriegProcInterval{500};
// Mobs one Blitzkrieg proc damages, the client's per-attack target cap
inline constexpr size_t kMaxBlitzkriegTargets = 15;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_BEAST_TAMER_CONSTANTS_H_
