#ifndef LONEMS_GAME_NPC_NPC_H_
#define LONEMS_GAME_NPC_NPC_H_

#include <cstdint>
#include <optional>
#include <string>

#include "net/packet.h"
#include "wz/field_info.h"

namespace lonems::game::field::star_planet {
class ScreenBoard;
}  // namespace lonems::game::field::star_planet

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

// The last LP 828 a script sent, replayed to users who enter later
struct NpcView {
  bool view = true;
  bool name_tag = true;
};

class Npc {
 public:
  Npc(const wz::FieldLife& life, bool moves);

  [[nodiscard]] const NpcSpawn& spawn() const { return spawn_; }
  // Added by a script, so a field data reload leaves it alone
  [[nodiscard]] bool script_spawned() const { return script_spawned_; }
  // The character whose leaving removes it, 0 for none
  [[nodiscard]] uint32_t script_owner() const { return script_owner_; }
  void set_script_spawned(const uint32_t owner) {
    script_spawned_ = true;
    script_owner_ = owner;
  }
  [[nodiscard]] const std::optional<NpcView>& view() const { return view_; }
  void set_view(const NpcView view) { view_ = view; }
  // LP 825 value, 0 while no script set one
  [[nodiscard]] int32_t forced_flip() const { return forced_flip_; }
  void set_forced_flip(const int32_t flip) { forced_flip_ = flip; }
  [[nodiscard]] bool enabled() const { return enabled_; }
  void set_enabled(const bool enabled) { enabled_ = enabled; }
  [[nodiscard]] uint32_t object_id() const { return object_id_; }
  void set_object_id(uint32_t object_id) { object_id_ = object_id; }
  // CNpcTemplate bMove. CNpc::OnMove 0xB65E20 reads a path only when set
  [[nodiscard]] bool moves() const { return moves_; }
  [[nodiscard]] int32_t template_id() const { return template_id_; }
  [[nodiscard]] int16_t x() const { return x_; }
  [[nodiscard]] int16_t y() const { return y_; }
  [[nodiscard]] uint32_t controller() const { return controller_; }
  void set_controller(uint32_t character_id) { controller_ = character_id; }
  // The controller's last path element, so newcomers see it there
  void OnMove(int16_t x, int16_t y, uint8_t move_action, int16_t foothold) {
    x_ = x;
    y_ = y;
    move_action_ = move_action;
    foothold_ = foothold;
  }

  // The field's Electronic Display, which CNpc::Init 0xB64F60 decodes
  void set_screen_board(const field::star_planet::ScreenBoard* board) {
    screen_board_ = board;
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
  const field::star_planet::ScreenBoard* screen_board_ = nullptr;
  uint32_t controller_ = 0;
  bool script_spawned_ = false;
  uint32_t script_owner_ = 0;
  std::optional<NpcView> view_;
  int32_t forced_flip_ = 0;
};

}  // namespace lonems::game::npc

#endif  // LONEMS_GAME_NPC_NPC_H_
