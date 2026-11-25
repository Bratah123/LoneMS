#include "game/npc/npc.h"

#include <cstdint>

#include "game/field/star_planet/screen_board.h"
#include "net/packet.h"
#include "wz/field_info.h"

namespace lonems::game::npc {

namespace {

// CNpc::Init +268 low bit is the facing. Polarity from emulators, not traced
uint8_t MoveActionFromLife(const wz::FieldLife& life) {
  return life.flip ? 0 : 1;
}

}  // namespace

NpcSpawn NpcSpawn::FromLife(const wz::FieldLife& life) {
  return NpcSpawn{.template_id = life.id,
                  .x = life.x,
                  .cy = life.cy,
                  .foothold = life.fh,
                  .rx0 = life.rx0,
                  .rx1 = life.rx1,
                  .flip = life.flip};
}

Npc::Npc(const wz::FieldLife& life, const bool moves)
    : spawn_(NpcSpawn::FromLife(life)),
      template_id_(life.id),
      moves_(moves),
      x_(static_cast<int16_t>(life.x)),
      y_(static_cast<int16_t>(life.cy)),
      move_action_(MoveActionFromLife(life)),
      foothold_(static_cast<int16_t>(life.fh)),
      rx0_(static_cast<int16_t>(life.rx0)),
      rx1_(static_cast<int16_t>(life.rx1)) {}

void Npc::EncodeInitData(net::OutPacket& packet) const {
  packet.Encode2(static_cast<uint16_t>(x_));
  packet.Encode2(static_cast<uint16_t>(y_));
  packet.Encode1(move_action_);
  packet.Encode2(static_cast<uint16_t>(foothold_));
  packet.Encode2(static_cast<uint16_t>(rx0_));
  packet.Encode2(static_cast<uint16_t>(rx1_));
  packet.Encode1(enabled_ ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(present_item_id_));
  packet.Encode1(present_time_state_);
  packet.Encode4(static_cast<uint32_t>(present_time_));
  packet.Encode4(static_cast<uint32_t>(fade_in_time_));
  packet.Encode4(static_cast<uint32_t>(unknown_visibility_type_732_));
  packet.EncodeStr(local_repeat_effect_);
  packet.Encode1(screen_board_ != nullptr ? 1 : 0);
  if (screen_board_ != nullptr) {
    field::star_planet::EncodeScreenInfo(packet, screen_board_->current());
  }
}

}  // namespace lonems::game::npc
