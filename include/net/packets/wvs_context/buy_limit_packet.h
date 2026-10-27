#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_BUY_LIMIT_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_BUY_LIMIT_PACKET_H_

#include <cstdint>
#include <span>

#include "game/character/character_records.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// LP 210, CWvsContext::OnSetBuyLimitCount 0x1694360: upserts one record
[[nodiscard]] OutPacket SetBuyLimitCount(
    const game::character::BuyLimitData& limit);

// LP 211, CWvsContext::OnResetBuyLimitCount 0x166EBC0: removes these
// item indices of the npc (never pass none, that clears the whole npc)
[[nodiscard]] OutPacket ResetBuyLimitCount(
    uint32_t npc_id, std::span<const uint16_t> item_indices);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_BUY_LIMIT_PACKET_H_
