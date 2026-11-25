#include "net/packets/field/star_planet_rps_packet.h"

#include <cstdint>
#include <string_view>
#include <utility>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::star_planet_rps {

void RpsScore::Encode(OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(life));
  packet.Encode8(score);
  packet.Encode8(save_score);
  packet.Encode8(rank_score);
}

OutPacket SPRpsGameInit(const int32_t round, const RpsScore& score) {
  OutPacket packet(opcode::Server::kSPRpsGameInit);
  packet.Encode4(static_cast<uint32_t>(round));
  score.Encode(packet);
  return packet;
}

OutPacket SPRpsGameState(const RpsGameState state) {
  OutPacket packet(opcode::Server::kSPRpsGameState);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(state)));
  return packet;
}

OutPacket SPRpsGameReady(const int32_t round) {
  OutPacket packet(opcode::Server::kSPRpsGameReady);
  packet.Encode4(static_cast<uint32_t>(round));
  return packet;
}

OutPacket SPRpsGameStart(const int32_t round, const int32_t limit_ms,
                         const RpsSelect server_select,
                         const int32_t mission_type,
                         const int32_t mission_sub) {
  OutPacket packet(opcode::Server::kSPRpsGameStart);
  packet.Encode4(static_cast<uint32_t>(round));
  packet.Encode4(static_cast<uint32_t>(limit_ms));
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(server_select)));
  packet.Encode4(static_cast<uint32_t>(mission_type));
  packet.Encode4(static_cast<uint32_t>(mission_sub));
  return packet;
}

OutPacket SPRpsGameScore(const RpsScore& score) {
  OutPacket packet(opcode::Server::kSPRpsGameScore);
  score.Encode(packet);
  return packet;
}

OutPacket SPRpsGameLeaveAck() {
  return OutPacket(opcode::Server::kSPRpsGameLeaveAck);
}

OutPacket SPRpsGameResult(const int32_t round, const RpsSelect server_select,
                          const RpsResult result, const RpsScore& score,
                          const std::string_view message) {
  OutPacket packet(opcode::Server::kSPRpsGameResult);
  packet.Encode4(static_cast<uint32_t>(round));
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(server_select)));
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(result)));
  score.Encode(packet);
  packet.EncodeStr(message);
  return packet;
}

}  // namespace lonems::net::packets::star_planet_rps
