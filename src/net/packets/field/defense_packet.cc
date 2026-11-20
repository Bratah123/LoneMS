#include "net/packets/field/defense_packet.h"

#include <cstdint>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::field {

OutPacket DefenseWave(const uint32_t wave) {
  OutPacket packet(opcode::Server::kDefenseWave);
  packet.Encode4(wave);
  return packet;
}

OutPacket DefenseLife(const uint32_t life) {
  OutPacket packet(opcode::Server::kDefenseLife);
  packet.Encode4(life);
  return packet;
}

OutPacket DefensePoint(const uint32_t points) {
  OutPacket packet(opcode::Server::kDefensePoint);
  packet.Encode4(points);
  return packet;
}

OutPacket DefenseResult(const DefenseResultRow& row) {
  OutPacket packet(opcode::Server::kDefenseResult);
  packet.Encode1(row.cleared ? 1 : 0);
  packet.Encode4(row.waves_cleared);
  packet.Encode4(row.life);
  packet.Encode4(row.kills);
  packet.Encode4(row.exp);
  return packet;
}

}  // namespace lonems::net::packets::field
