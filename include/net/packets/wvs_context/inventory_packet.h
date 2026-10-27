#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_INVENTORY_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_INVENTORY_PACKET_H_

#include "game/character/character_data.h"
#include "game/inventory/inventory_change.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnInventoryOperation 0x1708820, built after Apply
[[nodiscard]] OutPacket InventoryOperation(
    const game::inventory::InventoryChange& change,
    const game::character::CharacterData& character, bool excl_request_sent);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_INVENTORY_PACKET_H_
