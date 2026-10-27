#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_EVENT_LIST_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_EVENT_LIST_PACKET_H_

#include <cstdint>

#include "game/event/event_list.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnRequestEventList 0x1694F60, today as YYYYMMDD
[[nodiscard]] OutPacket RequestEventList(const game::event::EventList& list,
                                         int32_t today);

// CWvsContext::OnUpdateUIEventListInfo 0x1675720, one entry per listed event
[[nodiscard]] OutPacket UpdateUiEventListInfo(
    const game::event::EventList& list, int32_t today);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_EVENT_LIST_PACKET_H_
