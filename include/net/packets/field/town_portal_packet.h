#ifndef LONEMS_NET_PACKETS_FIELD_TOWN_PORTAL_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_TOWN_PORTAL_PACKET_H_

#include <cstdint>

#include "game/field/pool/town_portal_pool.h"
#include "net/packet.h"

namespace lonems::net::packets::town_portal {

// LP 849, CTownPortalPool::OnTownPortalCreated 0xD97000
[[nodiscard]] OutPacket TownPortalCreated(const game::field::TownPortal& portal,
                                          game::field::TownPortalState state);
// LP 850, CTownPortalPool::OnTownPortalRemoved 0xD96750
[[nodiscard]] OutPacket TownPortalRemoved(
    uint32_t owner_id, game::field::TownPortalRemoveType remove);

}  // namespace lonems::net::packets::town_portal

#endif  // LONEMS_NET_PACKETS_FIELD_TOWN_PORTAL_PACKET_H_
