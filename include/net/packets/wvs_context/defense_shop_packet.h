#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_DEFENSE_SHOP_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_DEFENSE_SHOP_PACKET_H_

#include <cstdint>

#include "game/constants/instance/defense_constants.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// CUIFieldItem::OnPacket 0xF80DC0, type 1: a refusal line and ItemUseFail
[[nodiscard]] OutPacket DefenseGameResponseShopFailed(
    game::constants::DefenseShopFailCode code);
// CUIFieldItem::OnPacket 0xF80DC0, type 2: "You used <item>." in chat
[[nodiscard]] OutPacket DefenseGameResponseShopUsed(int32_t item_id);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_DEFENSE_SHOP_PACKET_H_
