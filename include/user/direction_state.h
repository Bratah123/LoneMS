#ifndef LONEMS_USER_DIRECTION_STATE_H_
#define LONEMS_USER_DIRECTION_STATE_H_

#include <array>
#include <bitset>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "user/direction_mode.h"
#include "wz/field_info.h"

namespace lonems::user {

struct DeferredDirectionNode {
  uint8_t node = 0;
  // The EventQ entry its collision count picked
  uint8_t event = 0;
  uint8_t field_key = 0;
};

// Direction modes, camera and nodes of the field. Session only, never saved
struct DirectionState {
  bool direction_mode = false;
  bool in_game_direction_mode = false;
  InGameForcedFlip forced_flip = InGameForcedFlip::kNone;
  // LP 640 type 5, 7 or 8 took the camera off the user since the last type 6
  bool camera_moved = false;
  // Until then a delay or key pattern holds the client's exclusive flag
  std::chrono::steady_clock::time_point exclusive_until;
  // Nodes the client sent since the last LP 600, as it keeps them
  std::bitset<wz::kMaxDirectionNodes> visited_nodes;
  // Collisions with each node in this field, which pick its EventQ entry
  std::array<uint8_t, wz::kMaxDirectionNodes> node_counts{};
  // The node whose script runs. The client fires no node until LP 410
  std::optional<uint8_t> pending_node;
  // A pending node that fired while another script ran, started after it
  std::optional<DeferredDirectionNode> deferred_node;
  // LP 601 is on
  bool stand_alone = false;

  void ResetNodes() {
    visited_nodes.reset();
    node_counts.fill(0);
    pending_node.reset();
    deferred_node.reset();
  }
};

}  // namespace lonems::user

#endif  // LONEMS_USER_DIRECTION_STATE_H_
