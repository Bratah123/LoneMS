#include "net/packets/wvs_context/zero_packet.h"

#include <cstdint>

#include "game/character/character_data.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

OutPacket ZeroInfo(const game::character::ZeroInfo& zero_info,
                   const uint16_t fields) {
  OutPacket packet(opcode::Server::kZeroInfo);
  zero_info.Encode(packet, fields);
  return packet;
}

OutPacket ZeroWp(const int32_t wp) {
  OutPacket packet(opcode::Server::kZeroWP);
  packet.Encode4(static_cast<uint32_t>(wp));
  return packet;
}

OutPacket ZeroInfoSubHp(const bool is_beta, const int32_t sub_hp) {
  OutPacket packet(opcode::Server::kZeroInfoSubHP);
  packet.Encode1(is_beta ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(sub_hp));
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
