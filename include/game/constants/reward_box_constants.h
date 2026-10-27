#ifndef LONEMS_GAME_CONSTANTS_REWARD_BOX_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_REWARD_BOX_CONSTANTS_H_

#include <cstddef>

namespace lonems::game::constants {

// The most reward box entries loaded and sent in one LP 353 list
inline constexpr size_t kMaxRewardBoxItems = 100;
// reward_box_items.description is VARCHAR(255)
inline constexpr size_t kMaxRewardBoxDescriptionLength = 255;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_REWARD_BOX_CONSTANTS_H_
