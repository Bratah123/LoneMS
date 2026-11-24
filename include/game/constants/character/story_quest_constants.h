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

}

#endif
