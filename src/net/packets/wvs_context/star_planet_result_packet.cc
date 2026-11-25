#include "net/packets/wvs_context/star_planet_result_packet.h"

#include <cstdint>

#include "game/constants/star_planet/star_planet_constants.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::star_planet_result {

namespace {

using game::constants::StarPlanetMiniGame;

}  // namespace

void StarPlanetMiniGameResult::Encode(OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(mini_game_id));
  packet.Encode4(static_cast<uint32_t>(matching_type));
  packet.Encode4(static_cast<uint32_t>(result));
  packet.Encode4(static_cast<uint32_t>(star_point));
  packet.Encode4(static_cast<uint32_t>(mileage));
  packet.Encode4(static_cast<uint32_t>(total_rank));
  packet.Encode4(static_cast<uint32_t>(rank));
  const auto game = static_cast<StarPlanetMiniGame>(mini_game_id);
  switch (game) {
    case StarPlanetMiniGame::kOneCard:
      packet.Encode8(static_cast<uint64_t>(rank_score));
      packet.Encode4(static_cast<uint32_t>(play_count));
      packet.Encode4(static_cast<uint32_t>(play_rank_sum));
      packet.Encode4(static_cast<uint32_t>(win_count));
      return;
    case StarPlanetMiniGame::kMayhemTyping:
    case StarPlanetMiniGame::kMonsteropoly:
    case StarPlanetMiniGame::kStarStep:
      packet.Encode8(static_cast<uint64_t>(rank_score));
      packet.Encode4(static_cast<uint32_t>(play_count));
      packet.Encode4(static_cast<uint32_t>(play_rank_sum));
      return;
    case StarPlanetMiniGame::kYut:
      packet.Encode8(static_cast<uint64_t>(rank_score));
      packet.Encode4(static_cast<uint32_t>(win_count));
      packet.Encode4(static_cast<uint32_t>(lose_count));
      packet.Encode4(static_cast<uint32_t>(draw_count));
      return;
    case StarPlanetMiniGame::kSpeedRps:
    case StarPlanetMiniGame::kAttackTyping:
      packet.Encode8(static_cast<uint64_t>(high_score));
      packet.Encode4(static_cast<uint32_t>(play_count));
      return;
  }
}

OutPacket UIStarPlanetMiniGameResult(const StarPlanetMiniGameResult& result) {
  OutPacket packet(opcode::Server::kUIStarPlanetMiniGameResult);
  result.Encode(packet);
  return packet;
}

}  // namespace lonems::net::packets::star_planet_result
