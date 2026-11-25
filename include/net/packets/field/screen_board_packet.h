#ifndef LONEMS_NET_PACKETS_FIELD_SCREEN_BOARD_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_SCREEN_BOARD_PACKET_H_

#include <cstdint>

#include "game/field/star_planet/screen_board.h"
#include "net/packet.h"

namespace lonems::net::packets::npc_pool {

// CNpc::OnSetScreenInfo 0xB568A0, from the NPC pool
[[nodiscard]] OutPacket NpcSetScreenInfo(
    uint32_t object_id, const game::field::star_planet::ScreenInfo& info);

}  // namespace lonems::net::packets::npc_pool

#endif  // LONEMS_NET_PACKETS_FIELD_SCREEN_BOARD_PACKET_H_
