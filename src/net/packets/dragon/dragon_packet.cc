#include "net/packets/dragon/dragon_packet.h"

#include <cstdint>
#include <span>

#include "game/companion/companion.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::dragon {

OutPacket DragonEnterField(const uint32_t character_id,
                           const game::companion::Companion& companion,
                           const int16_t job) {
  OutPacket packet(opcode::Server::kDragonEnterField);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(int32_t{companion.x}));
  packet.Encode4(static_cast<uint32_t>(int32_t{companion.y}));
  packet.Encode1(companion.move_action);
  // 0x6EB185 reads this u16 and drops it
  packet.Encode2(companion.foothold);
  packet.Encode2(static_cast<uint16_t>(job));
  return packet;
}

OutPacket DragonMove(const uint32_t character_id,
                     const std::span<const uint8_t> raw_path) {
  OutPacket packet(opcode::Server::kDragonMove);
  packet.Encode4(character_id);
  packet.EncodeBuffer(raw_path);
  return packet;
}

}  // namespace lonems::net::packets::dragon
