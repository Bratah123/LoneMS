#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_ENTRUSTED_SHOP_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_ENTRUSTED_SHOP_PACKET_H_

#include <cstdint>

#include "game/constants/social/mini_room_constants.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// LP 71 CWvsContext::OnEntrustedShopCheckResult 0x17007D0, a bodiless result
[[nodiscard]] OutPacket EntrustedShopCheckResult(
    game::constants::EntrustedShopCheckResult result);

// LP 71 case 8: StringPool 4219 names the channel and field of the open store
[[nodiscard]] OutPacket EntrustedShopAlreadyOpen(int32_t field_id,
                                                 uint8_t channel);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_ENTRUSTED_SHOP_PACKET_H_
