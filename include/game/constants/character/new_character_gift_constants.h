#ifndef LONEMS_GAME_CONSTANTS_CHARACTER_NEW_CHARACTER_GIFT_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_CHARACTER_NEW_CHARACTER_GIFT_CONSTANTS_H_

#include <array>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

// The Junior World Tour Set, Etc.wz SetItemInfo 513, one piece per slot
inline constexpr std::array<int32_t, 7> kNewCharacterGiftItems = {
    1012512, 1022240, 1032250, 1113169, 1122302, 1132280, 1152175};

struct GiftStack {
  int32_t item_id = 0;
  int32_t count = 0;
};

// Power Elixirs, and the Fennec Fox whose Pet.wz info has permanent 1
inline constexpr auto kNewCharacterGiftStacks = std::to_array<GiftStack>({
    {.item_id = 2000005, .count = 100},
    {.item_id = 5000134, .count = 1},
});

inline constexpr int32_t kNewCharacterGiftMeso = 100'000;

struct LevelGift {
  int32_t level = 0;
  int32_t item_id = 0;
};

// Lowest level first. A level may hold several gifts
inline constexpr auto kLevelGifts = std::to_array<LevelGift>({
    {.level = 30, .item_id = 2430803},
    {.level = 60, .item_id = 2430806},
    {.level = 100, .item_id = 2431600},
    {.level = 100, .item_id = 1190300},
    {.level = 200, .item_id = 1190301},
    {.level = 250, .item_id = 1190302},
});

// Above every Quest.wz id. Its key holds the highest gift level given
inline constexpr uint16_t kLevelGiftRecord = 61100;
inline constexpr std::string_view kLevelGiftKey = "level";

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_CHARACTER_NEW_CHARACTER_GIFT_CONSTANTS_H_
