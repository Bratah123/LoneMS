#include "net/packets/field/visitor_packet.h"

#include <cstdint>
#include <utility>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::field {

OutPacket VisitorStageViewer(const VisitorBoard board) {
  OutPacket packet(opcode::Server::kVisitorStageViewer);
  packet.Encode4(std::to_underlying(board));
  return packet;
}

OutPacket VisitorRankBoardUpdate(const uint16_t kills, const uint16_t goal) {
  OutPacket packet(opcode::Server::kVisitorRankBoardUpdate);
  packet.Encode4(uint32_t{goal} << 16U | kills);
  return packet;
}

}  // namespace lonems::net::packets::field
