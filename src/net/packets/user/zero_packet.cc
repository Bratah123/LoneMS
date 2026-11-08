#include "net/packets/user/zero_packet.h"

#include <cstdint>

#include "game/character/avatar_look.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::user {

OutPacket ZeroTag(const uint32_t character_id,
                  const game::character::AvatarLook& look) {
  OutPacket packet(opcode::Server::kZeroTag);
  packet.Encode4(character_id);
  look.Encode(packet);
  return packet;
}

OutPacket ZeroLastAssistState(const uint32_t character_id) {
  OutPacket packet(opcode::Server::kZeroLastAssistState);
  packet.Encode4(character_id);
  return packet;
}

OutPacket ZeroCombatRecovery(const uint8_t skill_level, const int32_t amount) {
  OutPacket packet(opcode::Server::kZeroCombatRecovery);
  packet.Encode1(skill_level);
  packet.Encode4(static_cast<uint32_t>(amount));
  return packet;
}

// 0x149CD6B -> CWvsContext+29356, which 0x1249B1A matches to req/level
OutPacket ZeroLevelUpAlram(const int32_t req_level, const int32_t skill_id) {
  OutPacket packet(opcode::Server::kZeroLevelUpAlram);
  packet.Encode4(static_cast<uint32_t>(req_level));
  packet.Encode4(static_cast<uint32_t>(skill_id));
  return packet;
}

}  // namespace lonems::net::packets::user
