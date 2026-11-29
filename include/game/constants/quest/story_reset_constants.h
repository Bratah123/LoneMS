#ifndef LONEMS_GAME_CONSTANTS_QUEST_STORY_RESET_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_QUEST_STORY_RESET_CONSTANTS_H_

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

inline constexpr std::string_view kStoryResetDataFile =
    "timed_entries/story_entry.toml";
inline constexpr std::string_view kStoryResetRecordPrefix = "story.";
inline constexpr size_t kMaxStoryResetGroupKeyLength = 32;
inline constexpr size_t kMaxStoryResetNameLength = 64;
inline constexpr size_t kMaxStoryResetGroups = 16;
inline constexpr size_t kMaxStoryResetRequiredQuests = 16;
inline constexpr size_t kMaxStoryResetQuestRanges = 64;
inline constexpr size_t kMaxStoryResetQuests = 1024;
inline constexpr size_t kMaxStoryResetQuestExRows = 16;
inline constexpr size_t kMaxStoryResetQuestExKeys = 8;
inline constexpr size_t kMaxStoryResetQuestExKeyLength = 32;
inline constexpr size_t kMaxStoryResetTimedPrefixes = 8;
inline constexpr size_t kMinStoryResetTimedPrefixLength = 6;
inline constexpr int64_t kStoryResetMarkValue = 1;

}

#endif
