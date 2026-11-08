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

// A node that fired while another script ran, started once none is open
struct DeferredDirectionNode {
  // The EventQ entry its collision count picked
  uint8_t event = 0;
  uint8_t field_key = 0;
};

// The node whose script runs or waits. The client fires no node until LP 410
struct PendingDirectionNode {
  uint8_t node = 0;
  std::optional<DeferredDirectionNode> deferred;
};

// What LP 600 on holds, released when it goes off
struct InGameDirection {
  InGameForcedFlip forced_flip = InGameForcedFlip::kNone;
  // LP 640 type 5, 7 or 8 took the camera off the user since the last type 6
  bool camera_moved = false;
  // Until then a delay or key pattern holds the client's exclusive flag
  std::chrono::steady_clock::time_point exclusive_until;
};

// Direction modes, camera and nodes of the field. Session only, never saved
struct DirectionState {
  bool direction_mode = false;
  std::optional<InGameDirection> in_game_direction;
  // Nodes the client sent since the last LP 600, as it keeps them
  std::bitset<wz::kMaxDirectionNodes> visited_nodes;
  // Collisions with each node in this field, which pick its EventQ entry
  std::array<uint8_t, wz::kMaxDirectionNodes> node_counts{};
  std::optional<PendingDirectionNode> pending_node;
  // LP 601 is on
  bool stand_alone = false;

  [[nodiscard]] bool IsPendingNode(const uint8_t node) const {
    return pending_node.has_value() && pending_node->node == node;
  }
  [[nodiscard]] bool has_deferred_node() const {
    return pending_node.has_value() && pending_node->deferred.has_value();
  }
  // The scene setters are dropped while the in-game direction mode is off
  void set_camera_moved(const bool moved) {
    if (in_game_direction) {
      in_game_direction->camera_moved = moved;
    }
  }
  void set_exclusive_until(const std::chrono::steady_clock::time_point until) {
    if (in_game_direction) {
      in_game_direction->exclusive_until = until;
    }
  }
  void ResetNodes() {
    visited_nodes.reset();
    node_counts.fill(0);
    pending_node.reset();
  }
};

}  // namespace lonems::user

#endif  // LONEMS_USER_DIRECTION_STATE_H_
