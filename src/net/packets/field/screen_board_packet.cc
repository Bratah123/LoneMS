#include "net/packets/field/screen_board_packet.h"

#include <cstdint>

#include "game/field/star_planet/screen_board.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::npc_pool {

OutPacket NpcSetScreenInfo(const uint32_t object_id,
                           const game::field::star_planet::ScreenInfo& info) {
  OutPacket packet(opcode::Server::kNpcSetScreenInfo);
  packet.Encode4(object_id);
  game::field::star_planet::EncodeScreenInfo(packet, info);
  return packet;
}

}  // namespace lonems::net::packets::npc_pool
