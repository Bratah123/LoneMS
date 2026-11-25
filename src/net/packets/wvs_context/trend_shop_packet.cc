#include "net/packets/wvs_context/trend_shop_packet.h"

#include <cstdint>
#include <span>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

OutPacket UIStarPlanetTrendShop(
    const int32_t max_check_count,
    const std::span<const game::star_planet::StarPlanetTrendItem> items) {
  OutPacket packet(opcode::Server::kUIStarPlanetTrendShop);
  packet.Encode4(static_cast<uint32_t>(max_check_count));
  packet.Encode4(static_cast<uint32_t>(items.size()));
  for (const game::star_planet::StarPlanetTrendItem& item : items) {
    packet.Encode4(static_cast<uint32_t>(item.item_id));
  }
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
