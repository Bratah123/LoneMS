#ifndef LONEMS_NET_PACKETS_DRAGON_DRAGON_PACKET_H_
#define LONEMS_NET_PACKETS_DRAGON_DRAGON_PACKET_H_

#include <cstdint>
#include <span>

#include "game/companion/companion.h"
#include "net/packet.h"

namespace lonems::net::packets::dragon {

// CDragon::OnCreated 0x6EB0E0 (LP 499). The job must have a GetDragonIdx
[[nodiscard]] OutPacket DragonEnterField(
    uint32_t character_id, const game::companion::Companion& companion,
    int16_t job);
// CDragon::OnMove sub_6E9CC0 (LP 500): the path as the client sent it
[[nodiscard]] OutPacket DragonMove(uint32_t character_id,
                                   std::span<const uint8_t> raw_path);

}  // namespace lonems::net::packets::dragon

#endif  // LONEMS_NET_PACKETS_DRAGON_DRAGON_PACKET_H_
