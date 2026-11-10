#include "net/packets/user/soul_weapon_packet.h"

#include <cstdint>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::user {

OutPacket UserShowItemSkillSocketUpgradeEffect(const uint32_t character_id,
                                               const bool success) {
  OutPacket packet(opcode::Server::kUserShowItemSkillSocketUpgradeEffect);
  packet.Encode4(character_id);
  packet.Encode1(success ? 1 : 0);
  return packet;
}

OutPacket UserShowItemSkillOptionUpgradeEffect(const uint32_t character_id,
                                               const bool success,
                                               const bool destroyed) {
  OutPacket packet(opcode::Server::kUserShowItemSkillOptionUpgradeEffect);
  packet.Encode4(character_id);
  packet.Encode1(success ? 1 : 0);
  packet.Encode1(destroyed ? 1 : 0);
  return packet;
}

OutPacket UserSoulEffect(const uint32_t character_id, const bool on) {
  OutPacket packet(opcode::Server::kUserSoulEffect);
  packet.Encode4(character_id);
  packet.Encode1(on ? 1 : 0);
  return packet;
}

}  // namespace lonems::net::packets::user
