#include "net/packets/field/cook_packet.h"

#include <cstdint>
#include <span>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::field {

OutPacket CookSetRecipes(const std::span<const int32_t> mob_ids) {
  OutPacket packet(opcode::Server::kCookSetRecipes);
  packet.Encode4(static_cast<uint32_t>(mob_ids.size()));
  for (const int32_t mob_id : mob_ids) {
    packet.Encode4(static_cast<uint32_t>(mob_id));
  }
  return packet;
}

}  // namespace lonems::net::packets::field
