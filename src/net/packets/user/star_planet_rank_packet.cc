#include "net/packets/user/star_planet_rank_packet.h"

#include <utility>

#include "net/opcodes.h"

namespace lonems::net::packets::star_planet {

OutPacket UserStarPlanetPointInfo(const uint32_t character_id,
                                  const game::star_planet::StarPlanetRank& rank,
                                  const StarPlanetGradeChange grade_change) {
  OutPacket packet(opcode::Server::kUserStarPlanetPointInfo);
  packet.Encode4(character_id);
  rank.Encode(packet);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(grade_change)));
  return packet;
}

OutPacket UserStarPlanetAvatarLookSet(const uint32_t character_id,
                                      const std::span<const int32_t> item_ids) {
  OutPacket packet(opcode::Server::kUserStarPlanetAvatarLookSet);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(item_ids.size()));
  for (const int32_t item_id : item_ids) {
    packet.Encode4(static_cast<uint32_t>(item_id));
  }
  return packet;
}

}  // namespace lonems::net::packets::star_planet
