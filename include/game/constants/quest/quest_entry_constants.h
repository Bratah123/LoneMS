#ifndef LONEMS_GAME_CONSTANTS_QUEST_QUEST_ENTRY_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_QUEST_QUEST_ENTRY_CONSTANTS_H_

#include <cstddef>
#include <string_view>

namespace lonems::game::constants {

inline constexpr std::string_view kQuestEntryDataFile =
    "timed_entries/quest_entry.toml";
// Timed record of a quest group, holding the period it was last reset in
inline constexpr std::string_view kQuestEntryRecordPrefix = "quest.";
inline constexpr size_t kMaxQuestEntryGroupKeyLength = 32;
inline constexpr size_t kMaxQuestEntryNameLength = 64;
inline constexpr size_t kMaxQuestEntryGroups = 64;
inline constexpr size_t kMaxQuestEntryQuests = 64;
inline constexpr size_t kMaxQuestEntryCounters = 32;
inline constexpr size_t kMaxQuestEntryCounterKeys = 8;
inline constexpr size_t kMaxQuestEntryCounterKeyLength = 32;
// The value a counter key goes back to at a reset
inline constexpr std::string_view kQuestEntryCounterReset = "0";

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_QUEST_QUEST_ENTRY_CONSTANTS_H_
