#ifndef LONEMS_GAME_NPC_NPC_H_
#define LONEMS_GAME_NPC_NPC_H_

#include <cstdint>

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
  [[nodiscard]] int32_t template_id() const { return spawn_.template_id; }
  [[nodiscard]] uint32_t controller() const { return controller_; }
  void set_controller(uint32_t character_id) { controller_ = character_id; }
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
  uint32_t controller_ = 0;
  int16_t x_;
  int16_t y_;
  int16_t foothold_;
  uint8_t move_action_;
  bool moves_;
};

}  // namespace lonems::game::npc

#endif  // LONEMS_GAME_NPC_NPC_H_
