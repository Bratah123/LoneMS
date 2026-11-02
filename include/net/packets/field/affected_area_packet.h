#ifndef LONEMS_NET_PACKETS_FIELD_AFFECTED_AREA_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_AFFECTED_AREA_PACKET_H_

#include "game/field/pool/affected_area_pool.h"
#include "net/packet.h"

namespace lonems::net::packets::affected_area {

// LP 846, CAffectedAreaPool::OnAffectedAreaCreated 0x4C6990
[[nodiscard]] OutPacket AffectedAreaCreated(
    const game::field::AffectedArea& area);

// LP 848, CAffectedAreaPool::OnAffectedAreaRemoved 0x4C5510
[[nodiscard]] OutPacket AffectedAreaRemoved(
    const game::field::AffectedArea& area, bool explode);

}  // namespace lonems::net::packets::affected_area

#endif  // LONEMS_NET_PACKETS_FIELD_AFFECTED_AREA_PACKET_H_
