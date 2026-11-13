#include "net/packets/field/open_gate_packet.h"

#include <cstdint>
#include <utility>

#include "game/field/pool/open_gate_pool.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::open_gate {

OutPacket OpenGateCreated(const game::field::OpenGate& gate,
                          const game::field::OpenGateEnterType enter) {
  OutPacket packet(opcode::Server::kOpenGateCreated);
  packet.Encode1(std::to_underlying(enter));
  packet.Encode4(gate.owner_id);
  packet.Encode2(static_cast<uint16_t>(gate.x));
  packet.Encode2(static_cast<uint16_t>(gate.y));
  packet.Encode1(std::to_underlying(gate.slot));
  packet.Encode4(gate.party_id);
  return packet;
}

OutPacket OpenGateRemoved(const uint32_t owner_id,
                          const game::field::OpenGateSlot slot,
                          const game::field::OpenGateRemoveType remove) {
  OutPacket packet(opcode::Server::kOpenGateRemoved);
  packet.Encode1(std::to_underlying(remove));
  packet.Encode4(owner_id);
  packet.Encode1(std::to_underlying(slot));
  return packet;
}

}  // namespace lonems::net::packets::open_gate
