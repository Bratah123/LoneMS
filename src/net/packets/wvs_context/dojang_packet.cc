#include "net/packets/wvs_context/dojang_packet.h"

#include "net/opcodes.h"
#include "world/dojang/dojang_ranking.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnDojangRankingResult 0x1694750
OutPacket DojangRankingResult(
    const std::span<const world::dojang::DojangRanker> rows) {
  OutPacket packet(opcode::Server::kDojangRankingResult);
  packet.Encode4(static_cast<uint32_t>(rows.size()));
  for (const auto& row : rows) {
    packet.Encode2(row.rank);
    packet.EncodeStr(row.name);
    packet.Encode8(row.seconds);
  }
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
