#include "net/packets/field/field_packet.h"

#include <cstdint>

#include "game/field/quick_move.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::field {

OutPacket ChangeMobZone(const uint32_t mob_id, const int32_t zone) {
  OutPacket packet(opcode::Server::kChangeMobZone);
  packet.Encode4(mob_id);
  packet.Encode4(static_cast<uint32_t>(zone));
  return packet;
}

OutPacket SetQuickMoveInfo(const game::field::QuickMoveList& list) {
  OutPacket packet(opcode::Server::kSetQuickMoveInfo);
  packet.Encode1(static_cast<uint8_t>(list.entries().size()));
  for (const game::field::QuickMoveInfo* info : list.entries()) {
    info->Encode(packet);
  }
  return packet;
}

OutPacket TransferFieldReqIgnored(const TransferFieldReqIgnoredCode code) {
  OutPacket packet(opcode::Server::kTransferFieldReqIgnored);
  packet.Encode1(static_cast<uint8_t>(code));
  return packet;
}

OutPacket TransferChannelReqIgnored(const TransferChannelReqIgnoredCode code) {
  OutPacket packet(opcode::Server::kTransferChannelReqIgnored);
  packet.Encode1(static_cast<uint8_t>(code));
  return packet;
}

}  // namespace lonems::net::packets::field
