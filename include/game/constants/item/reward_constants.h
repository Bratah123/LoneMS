#ifndef LONEMS_GAME_CONSTANTS_ITEM_REWARD_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_ITEM_REWARD_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// A reward chance is in millionths, so this one always drops
inline constexpr int32_t kRewardProbMax = 1'000'000;

// The chance a mob with no meso entry drops mesos
inline constexpr int32_t kMesoDropProb = 600'000;
// A meso drop is level * [min, max] / 10 mesos, at least 1
inline constexpr int32_t kMesoPerLevelMin = 30;
inline constexpr int32_t kMesoPerLevelMax = 60;
inline constexpr int32_t kMesoPerLevelDivisor = 10;
// Bosses drop mesos only from their own meso entry
inline constexpr bool kBossUsesMesoRule = false;
inline constexpr int32_t kMaxMesoPiles = 16;

// ExpBuffRate n is the whole EXP percent, so only the part past this adds
inline constexpr int32_t kExpBuffRateWhole = 100;

// A kill's attackers and up to five party members of each in the field
inline constexpr size_t kMaxExpSharers = 192;
// Percent of a party's EXP its top damager gets on top of its level share
inline constexpr int64_t kPartyTopDamagerExpPercent = 60;
// Percent of a party's EXP split by each eligible member's level
inline constexpr int64_t kPartyLevelExpPercent = 40;
// A member who dealt no damage shares from this many levels below the mob
inline constexpr int32_t kPartyLeechLevelRange = 5;
// A party whose eligible levels span more than this splits by damage alone
inline constexpr int32_t kMaxPartyLevelGap = 40;
// The party bonus of two eligible members, in percent
inline constexpr int64_t kPartyBonusBaseR = 10;
// The party bonus each eligible member past the second adds, in percent
inline constexpr int64_t kPartyBonusPerMemberR = 5;

// At most this many drops come from one kill
inline constexpr size_t kMaxRewardsPerKill = 128;
// The gap between two drops of one kill, in pixels
inline constexpr int32_t kDropSpacing = 25;
// A drop lands on a floor up to this far above where it starts, in pixels
inline constexpr int32_t kDropFloorSearchRise = 40;
// A drop spread past the end of its platform stays this far inside it
inline constexpr int32_t kDropPlatformEdgeMargin = 10;
// The most connected footholds a spread drop walks along its platform
inline constexpr int32_t kMaxDropFootholdSteps = 64;
// A kill's drops wait at most this long for the killing hit to show
inline constexpr std::chrono::milliseconds kMaxDropHitDelay{1500};
// A kill's drops appear at most this long after the kill
inline constexpr std::chrono::milliseconds kMaxMobDropDelay{5000};

// A drop leaves the field this long after it appeared
inline constexpr std::chrono::seconds kDropExpireTime{180};
// CDropPool::Update 0x6F5DA0 removes a drop that is not bReal by then
inline constexpr std::chrono::milliseconds kFadingOutDropLifetime{3000};
// Only the owner may pick a drop up for this long
inline constexpr std::chrono::seconds kDropOwnershipTime{15};
// The most drops one field holds, the oldest expires first
inline constexpr size_t kMaxDropsPerField = 500;
// How far a pickup may be from the drop, in pixels
inline constexpr int32_t kDropPickUpRangeX = 150;
inline constexpr int32_t kDropPickUpRangeY = 100;

inline constexpr size_t kMaxBoxEntries = 128;
inline constexpr size_t kMaxBoxEntryJobs = 32;
inline constexpr int32_t kMaxBoxJobCategory = 9;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_ITEM_REWARD_CONSTANTS_H_
