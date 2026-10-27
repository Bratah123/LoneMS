#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_PACKET_H_

#include "game/character/character_records.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

[[nodiscard]] OutPacket EventNameTag(
    const game::character::CharacterRecords& records);

[[nodiscard]] OutPacket SetExclRequestSent();

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_PACKET_H_
