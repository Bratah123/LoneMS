#ifndef LONEMS_GAME_CONSTANTS_BOSS_BOSS_ENTRY_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_BOSS_BOSS_ENTRY_CONSTANTS_H_

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

inline constexpr std::string_view kBossEntryRecordPrefix = "boss.";
inline constexpr size_t kMaxBossEntryGroupKeyLength = 32;
inline constexpr size_t kMaxBossEntryGroups = 64;
inline constexpr int32_t kMaxBossEntryLimit = 100;
inline constexpr std::string_view kBossEntryDataFile = "boss_entry.toml";

}  // namespace lonems::game::constants

#endif
