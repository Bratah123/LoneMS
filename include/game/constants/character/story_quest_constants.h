#ifndef LONEMS_GAME_CONSTANTS_CHARACTER_STORY_QUEST_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_CHARACTER_STORY_QUEST_CONSTANTS_H_

#include <array>
#include <cstdint>

namespace lonems::game::constants {

struct QuestIdRange {
  uint16_t first = 0;
  uint16_t last = 0;
};

inline constexpr auto kRootAbyssStoryQuests = std::to_array<QuestIdRange>({
    {.first = 30000, .last = 30000},
    {.first = 30002, .last = 30013},
});

inline constexpr auto kGolluxStoryQuests = std::to_array<QuestIdRange>({
    {.first = 31240, .last = 31259},
    {.first = 17500, .last = 17523},
});

inline constexpr auto kRanmaruStoryQuestsHayato = std::to_array<QuestIdRange>({
    {.first = 57475, .last = 57476},
});

inline constexpr auto kRanmaruStoryQuestsKanna = std::to_array<QuestIdRange>({
    {.first = 57477, .last = 57478},
});

inline constexpr auto kRanmaruStoryQuestsOthers = std::to_array<QuestIdRange>({
    {.first = 57479, .last = 57480},
});

inline constexpr auto kPrincessNoStoryQuests = std::to_array<QuestIdRange>({
    {.first = 58910, .last = 58911},
    {.first = 58913, .last = 58914},
    {.first = 58916, .last = 58947},
    {.first = 58950, .last = 58956},
    {.first = 58963, .last = 58968},
});

}  // namespace lonems::game::constants

#endif
