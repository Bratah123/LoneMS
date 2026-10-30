#include "net/packets/field/field_packet.h"

#include <cstdint>
#include <string_view>

#include "game/field/quick_move/quick_move.h"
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

OutPacket Clock(const int32_t seconds) {
  OutPacket packet(opcode::Server::kClock);
  packet.Encode1(static_cast<uint8_t>(ClockType::kCountdown));
  packet.Encode4(static_cast<uint32_t>(seconds));
  return packet;
}

OutPacket DestroyClock() { return OutPacket(opcode::Server::kDestroyClock); }

OutPacket ZakumTimer(const ClosingNoticeKind kind, const int32_t minutes) {
  OutPacket packet(opcode::Server::kZakumTimer);
  packet.Encode1(static_cast<uint8_t>(kind));
  packet.Encode4(static_cast<uint32_t>(minutes));
  return packet;
}

OutPacket HorntailCaveClosureNotice(const ClosingNoticeKind kind,
                                    const int32_t minutes) {
  OutPacket packet(opcode::Server::kHorntailCaveClosureNotice);
  packet.Encode1(static_cast<uint8_t>(kind));
  packet.Encode4(static_cast<uint32_t>(minutes));
  return packet;
}

OutPacket ChatLetClientConnect(const uint32_t character_id) {
  OutPacket packet(opcode::Server::kChatLetClientConnect);
  packet.Encode4(character_id);
  return packet;
}

OutPacket GroupMessage(const GroupMessageType type, const std::string_view name,
                       const std::string_view text) {
  OutPacket packet(opcode::Server::kGroupMessage);
  packet.Encode1(static_cast<uint8_t>(type));
  packet.EncodeStr(name);
  packet.EncodeStr(text);
  return packet;
}

}  // namespace lonems::net::packets::field
