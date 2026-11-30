#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_ENTRUSTED_SHOP_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_ENTRUSTED_SHOP_PACKET_H_

#include <cstdint>

#include "game/constants/social/mini_room_constants.h"
#include "game/mini_room/shop/shop.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// LP 71 CWvsContext::OnEntrustedShopCheckResult 0x17007D0, a bodiless result
[[nodiscard]] OutPacket EntrustedShopCheckResult(
    game::constants::EntrustedShopCheckResult result);

// OnEntrustedShopCheckResult 0x17007D0 case 8 names the store's channel, 4219
[[nodiscard]] OutPacket EntrustedShopAlreadyOpen(int32_t field_id,
                                                 uint8_t channel);

// OnEntrustedShopCheckResult 0x17007D0 case 16 skips the field id, asks 4220
[[nodiscard]] OutPacket EntrustedShopGetPosResult(int32_t field_id,
                                                  uint8_t channel);

// OnEntrustedShopCheckResult 0x17007D0 case 17 asks 4215, then sends CP 321/31
[[nodiscard]] OutPacket EntrustedShopEnter(
    uint32_t sn, const game::mini_room::RemoteShopControl& control);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_ENTRUSTED_SHOP_PACKET_H_
