#ifndef LONEMS_NET_PACKETS_USER_STAR_PLANET_RANK_PACKET_H_
#define LONEMS_NET_PACKETS_USER_STAR_PLANET_RANK_PACKET_H_

#include <cstdint>
#include <span>

#include "game/star_planet/star_planet.h"
#include "net/packet.h"

namespace lonems::net::packets::star_planet {

// CUser::StarPlanetGradeUpDown 0x141AAC0: -1 opens UI 232, +1 UI 231
enum class StarPlanetGradeChange : int32_t {
  kDown = -1,
  kNone = 0,
  kUp = 1,
};

// CUser::OnStarPlanetPointInfo 0x1444A00, from the user pool
[[nodiscard]] OutPacket UserStarPlanetPointInfo(
    uint32_t character_id, const game::star_planet::StarPlanetRank& rank,
    StarPlanetGradeChange grade_change);

// CUser::OnStarPlanetAvatarLookSet 0x1470FE0: n = 0 restores the look
[[nodiscard]] OutPacket UserStarPlanetAvatarLookSet(
    uint32_t character_id, std::span<const int32_t> item_ids);

}  // namespace lonems::net::packets::star_planet

#endif  // LONEMS_NET_PACKETS_USER_STAR_PLANET_RANK_PACKET_H_
