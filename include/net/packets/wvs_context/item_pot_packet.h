#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_ITEM_POT_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_ITEM_POT_PACKET_H_

#include <cstdint>

#include "game/character/character_records.h"
#include "game/profession/item_pot.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnItemPotChange 0x1721EC0. A true excl opens CUIItemPot
[[nodiscard]] OutPacket ItemPotChange(
    bool excl_and_open_ui, uint8_t slot_index, uint32_t flags,
    const game::character::ItemPotSlot& slot,
    const game::profession::ItemPotRequestInfo& info);

// CWvsContext::OnSetItemCoolTime 0x16754D0: the client adds info/limitMin
[[nodiscard]] OutPacket SetItemCoolTime(int32_t item_id);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_ITEM_POT_PACKET_H_
