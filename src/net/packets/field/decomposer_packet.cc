#include "net/packets/field/decomposer_packet.h"

#include <cstdint>
#include <utility>

#include "game/field/pool/decomposer_pool.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::decomposer {

OutPacket PersonalDecomposerCreated(const game::field::Decomposer& decomposer) {
  OutPacket packet(opcode::Server::kPersonalDecomposerCreated);
  packet.Encode4(decomposer.owner_id);
  packet.EncodeStr(decomposer.owner_name);
  packet.Encode4(static_cast<uint32_t>(int32_t{decomposer.x}));
  packet.Encode4(static_cast<uint32_t>(int32_t{decomposer.y}));
  packet.Encode2(static_cast<uint16_t>(decomposer.foothold));
  packet.Encode4(static_cast<uint32_t>(decomposer.item_id));
  packet.Encode4(static_cast<uint32_t>(decomposer.fee));
  return packet;
}

OutPacket DecomposerLeaveField(const uint32_t owner_id,
                               const DecomposerLeaveReason reason) {
  OutPacket packet(opcode::Server::kDecomposerLeaveField);
  packet.Encode4(owner_id);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(reason)));
  return packet;
}

}  // namespace lonems::net::packets::decomposer
