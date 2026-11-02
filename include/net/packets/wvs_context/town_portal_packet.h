#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_TOWN_PORTAL_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_TOWN_PORTAL_PACKET_H_

#include "net/packet.h"
#include "world/party/party.h"

namespace lonems::net::packets::wvs_context {

// LP 107, CWvsContext::OnTownPortal 0x16CF2B0: the solo door, or none
[[nodiscard]] OutPacket TownPortal(const world::party::TownPortal& portal);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_TOWN_PORTAL_PACKET_H_
