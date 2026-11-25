#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_TREND_SHOP_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_TREND_SHOP_PACKET_H_

#include <cstdint>
#include <span>

#include "game/star_planet/star_planet_data.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnUIStarPlanetTrendShop 0x16AF850 opens UI 235
[[nodiscard]] OutPacket UIStarPlanetTrendShop(
    int32_t max_check_count,
    std::span<const game::star_planet::StarPlanetTrendItem> items);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_TREND_SHOP_PACKET_H_
