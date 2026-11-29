#ifndef LONEMS_GAME_CONSTANTS_BOSS_BOSS_ENTRY_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_BOSS_BOSS_ENTRY_CONSTANTS_H_

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "game/constants/character/timed_record_constants.h"

namespace lonems::game::constants {

inline constexpr std::string_view kBossEntryRecordPrefix = "boss.";
inline constexpr std::string_view kBossClearRecordPrefix = "clears.";
// The record holds the Unix second the next entry opens, never resets
inline constexpr std::string_view kBossCooldownRecordPrefix = "cooldown.";
inline constexpr int32_t kMinBossCooldownHours = 1;
inline constexpr int32_t kMaxBossCooldownHours = 8760;
inline constexpr int32_t kMinBossEntryChannel = 1;
inline constexpr int32_t kMaxBossEntryChannel = 255;
inline constexpr int32_t kMinBossEntryItemLevel = 1;
inline constexpr int32_t kMaxBossEntryItemLevel = 255;
inline constexpr std::string_view kBossClearLockRecordSuffix = ".cleared";
inline constexpr std::string_view kBossClearLockWeek = "week";
inline constexpr int64_t kBossClearLockValue = 1;
inline constexpr int32_t kMinRequiredBossClears = 1;
inline constexpr int32_t kMaxRequiredBossClears = 1000;
inline constexpr size_t kMaxBossEntryGroupKeyLength = 32;
static_assert(kBossEntryRecordPrefix.size() + kMaxBossEntryGroupKeyLength +
                  kBossClearLockRecordSuffix.size() <=
              kMaxTimedRecordKeyLength);
inline constexpr size_t kMaxBossEntryGroups = 64;
inline constexpr int32_t kMaxBossEntryLimit = 100;
inline constexpr size_t kMaxBossEntryRequiredQuests = 8;
inline constexpr int32_t kMinBossEntryWindowMinutes = 1;
inline constexpr int32_t kMaxBossEntryWindowMinutes = 10080;
// A group with no boss_party is not in BossParty.img and has one difficulty
inline constexpr int32_t kNoBossPartyIndex = -1;
inline constexpr int32_t kOwnBossGradeDifficulty = 1;
inline constexpr std::string_view kBossEntryDataFile =
    "timed_entries/boss_entry.toml";

}  // namespace lonems::game::constants

#endif
