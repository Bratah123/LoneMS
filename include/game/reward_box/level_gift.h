#ifndef LONEMS_GAME_REWARD_BOX_LEVEL_GIFT_H_
#define LONEMS_GAME_REWARD_BOX_LEVEL_GIFT_H_

#include <cstdint>
#include <vector>

#include "game/reward_box/reward_box.h"

namespace lonems::game::reward_box {

// The entries a new character finds in its reward box, the sn still 0
[[nodiscard]] std::vector<RewardBoxItem> MakeNewCharacterGifts(int64_t now);

}  // namespace lonems::game::reward_box

#endif  // LONEMS_GAME_REWARD_BOX_LEVEL_GIFT_H_
