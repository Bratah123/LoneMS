#include "game/npc/npc.h"

#include <cstdint>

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
      x_(static_cast<int16_t>(life.x)),
      y_(static_cast<int16_t>(life.cy)),
      foothold_(static_cast<int16_t>(life.fh)),
      move_action_(MoveActionFromLife(life)),
      moves_(moves) {}

void Npc::EncodeInitData(net::OutPacket& packet) const {
  packet.Encode2(static_cast<uint16_t>(x_));
  packet.Encode2(static_cast<uint16_t>(y_));
  packet.Encode1(move_action_);
  packet.Encode2(static_cast<uint16_t>(foothold_));
  packet.Encode2(static_cast<uint16_t>(static_cast<int16_t>(spawn_.rx0)));
  packet.Encode2(static_cast<uint16_t>(static_cast<int16_t>(spawn_.rx1)));
  packet.Encode1(1);   // enabled
  packet.Encode4(0);   // present_item_id
  packet.Encode1(0);   // present_time_state
  packet.Encode4(0);   // present_time
  packet.Encode4(0);   // fade_in_time
  packet.Encode4(0);   // unknown_visibility_type_732
  packet.EncodeStr("");
  packet.Encode1(0);   // has_screen_info
}

}  // namespace lonems::game::npc
