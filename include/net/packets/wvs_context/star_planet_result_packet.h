#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_STAR_PLANET_RESULT_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_STAR_PLANET_RESULT_PACKET_H_

#include <cstdint>

#include "net/packet.h"

namespace lonems::net::packets::star_planet_result {

// CWvsContext::OnUIStarPlanetMiniGameResult 0x166F660
struct StarPlanetMiniGameResult {
  int32_t mini_game_id = 0;
  int32_t matching_type = 0;
  int32_t result = 0;
  int32_t star_point = 0;
  int32_t mileage = 0;
  int32_t total_rank = 0;
  int32_t rank = 0;
  int64_t rank_score = 0;
  int64_t high_score = 0;
  int32_t play_count = 0;
  int32_t play_rank_sum = 0;
  int32_t win_count = 0;
  int32_t lose_count = 0;
  int32_t draw_count = 0;

  // The tail depends on the game id. An unknown id opens no window
  void Encode(OutPacket& packet) const;
};

// Every field entry closes the window, so it follows the SetField
[[nodiscard]] OutPacket UIStarPlanetMiniGameResult(
    const StarPlanetMiniGameResult& result);

}  // namespace lonems::net::packets::star_planet_result

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_STAR_PLANET_RESULT_PACKET_H_
