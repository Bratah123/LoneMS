#include "net/packets/user/beast_tamer_packet.h"

#include <cstdint>
#include <utility>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::user {

namespace {

// CBeastTamerHawk_OnTarget 0x57EBD0 stores it at +40, which nothing reads
constexpr uint8_t kUnknownHawkTargetFlag = 0;

}  // namespace

OutPacket BeastTamerEarTailVisible(const uint32_t character_id,
                                   const BeastTamerEarTailPart part,
                                   const bool visible) {
  OutPacket packet(opcode::Server::kBeastTamerEarTailVisible);
  packet.Encode4(character_id);
  packet.Encode1(std::to_underlying(part));
  packet.Encode1(visible ? 1 : 0);
  return packet;
}

OutPacket UserBeastTamerHawkTarget(const uint32_t character_id,
                                   const BeastTamerHawkState state,
                                   const uint32_t mob_id) {
  OutPacket packet(opcode::Server::kUserBeastTamerHawkTarget);
  packet.Encode4(character_id);
  packet.Encode1(std::to_underlying(state));
  packet.Encode4(mob_id);
  packet.Encode1(kUnknownHawkTargetFlag);
  return packet;
}

}  // namespace lonems::net::packets::user
