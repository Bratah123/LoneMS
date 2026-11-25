#include "net/packets/field/star_planet_matching_packet.h"

#include <cstdint>
#include <span>
#include <utility>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::star_planet_matching {

namespace {

// CStarPlanetMatchingMan::OnError 0xCFF0F0 decodes it and never reads it
constexpr int32_t kUnknownMatchingErrorArg = 0;

OutPacket MatchingGameOnly(const opcode::Server opcode,
                           const int32_t mini_game_type) {
  OutPacket packet(opcode);
  packet.Encode4(static_cast<uint32_t>(mini_game_type));
  return packet;
}

}  // namespace

OutPacket StarPlanetMatchingOpenUI(
    const int32_t mini_game_type, const uint32_t party_boss_id,
    const bool in_party, const int32_t min_user, const int32_t max_user,
    const std::span<const StarPlanetMatchingCategory> categories) {
  OutPacket packet(opcode::Server::kStarPlanetMatchingOpenUI);
  packet.Encode4(static_cast<uint32_t>(mini_game_type));
  packet.Encode4(party_boss_id);
  packet.Encode4(in_party ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(min_user));
  packet.Encode4(static_cast<uint32_t>(max_user));
  packet.Encode4(static_cast<uint32_t>(categories.size()));
  for (const StarPlanetMatchingCategory& category : categories) {
    packet.Encode4(static_cast<uint32_t>(category.category));
    packet.Encode4(static_cast<uint32_t>(category.options.size()));
    for (const int32_t option : category.options) {
      packet.Encode4(static_cast<uint32_t>(option));
    }
  }
  return packet;
}

OutPacket StarPlanetMatchingRegisterAck(const int32_t mini_game_type) {
  return MatchingGameOnly(opcode::Server::kStarPlanetMatchingRegisterAck,
                          mini_game_type);
}

OutPacket StarPlanetMatchingUnRegisterAck(const int32_t mini_game_type) {
  return MatchingGameOnly(opcode::Server::kStarPlanetMatchingUnRegisterAck,
                          mini_game_type);
}

OutPacket StarPlanetMatchingWaitAssent(const int32_t mini_game_type) {
  return MatchingGameOnly(opcode::Server::kStarPlanetMatchingWaitAssent,
                          mini_game_type);
}

OutPacket StarPlanetMatchingTransfer(const int32_t mini_game_type) {
  return MatchingGameOnly(opcode::Server::kStarPlanetMatchingTransfer,
                          mini_game_type);
}

OutPacket StarPlanetMatchingError(const int32_t mini_game_type,
                                  const StarPlanetMatchingErrorCode error) {
  OutPacket packet(opcode::Server::kStarPlanetMatchingError);
  packet.Encode4(static_cast<uint32_t>(mini_game_type));
  packet.Encode4(static_cast<uint32_t>(kUnknownMatchingErrorArg));
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(error)));
  return packet;
}

}  // namespace lonems::net::packets::star_planet_matching
