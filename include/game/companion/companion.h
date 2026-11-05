#ifndef LONEMS_GAME_COMPANION_COMPANION_H_
#define LONEMS_GAME_COMPANION_COMPANION_H_

#include <cstdint>

namespace lonems::game::companion {

// A per-user object other players see next to its owner (the Evan dragon)
struct Companion {
  int16_t x = 0;
  int16_t y = 0;
  uint16_t foothold = 0;
  uint8_t move_action = 0;
  // The NPC a click on it opens, 0 for none
  int32_t npc_template_id = 0;
};

}  // namespace lonems::game::companion

#endif  // LONEMS_GAME_COMPANION_COMPANION_H_
