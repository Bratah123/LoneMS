#ifndef LONEMS_GAME_NPC_NPC_H_
#define LONEMS_GAME_NPC_NPC_H_

#include <cstdint>
#include <string>

#include "net/packet.h"
#include "wz/field_info.h"

namespace lonems::game::npc {

// Where an NPC was placed, so a field data reload can match placements
struct NpcSpawn {
  int32_t template_id = 0;
  int32_t x = 0;
  int32_t cy = 0;
  int32_t foothold = 0;
  int32_t rx0 = 0;
  int32_t rx1 = 0;
  bool flip = false;

  bool operator==(const NpcSpawn&) const = default;
  [[nodiscard]] static NpcSpawn FromLife(const wz::FieldLife& life);
};

class Npc {
 public:
  Npc(const wz::FieldLife& life, bool moves);

  [[nodiscard]] const NpcSpawn& spawn() const { return spawn_; }
  [[nodiscard]] uint32_t object_id() const { return object_id_; }
  void set_object_id(uint32_t object_id) { object_id_ = object_id; }
  // CNpcTemplate bMove. CNpc::OnMove 0xB65E20 reads a path only when set
  [[nodiscard]] bool moves() const { return moves_; }
  [[nodiscard]] int32_t template_id() const { return template_id_; }
  [[nodiscard]] uint32_t controller() const { return controller_; }
  void set_controller(uint32_t character_id) { controller_ = character_id; }
  // A Quick Move NPC exists only for the user who asked for it
  [[nodiscard]] uint32_t owner() const { return owner_; }
  void set_owner(uint32_t character_id) { owner_ = character_id; }
  [[nodiscard]] bool IsVisibleTo(uint32_t character_id) const {
    return owner_ == 0 || owner_ == character_id;
  }
  // The controller's last path element, so newcomers see it there
  void OnMove(int16_t x, int16_t y, uint8_t move_action, int16_t foothold) {
    x_ = x;
    y_ = y;
    move_action_ = move_action;
    foothold_ = foothold;
  }

  // CNpc::Init 0xB64F60, after the object id and template id
  void EncodeInitData(net::OutPacket& packet) const;

 private:
  NpcSpawn spawn_;
  uint32_t object_id_ = 0;
  int32_t template_id_;
  bool moves_;
  int16_t x_;
  int16_t y_;
  uint8_t move_action_;
  int16_t foothold_;
  int16_t rx0_;
  int16_t rx1_;
  bool enabled_ = true;
  int32_t present_item_id_ = 0;
  uint8_t present_time_state_ = 0;
  int32_t present_time_ = 0;
  int32_t fade_in_time_ = 0;
  int32_t unknown_visibility_type_732_ = 0;
  std::string local_repeat_effect_;
  bool has_screen_info_ = false;
  uint32_t controller_ = 0;
  uint32_t owner_ = 0;
};

}  // namespace lonems::game::npc

#endif  // LONEMS_GAME_NPC_NPC_H_
