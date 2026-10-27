#ifndef LONEMS_NET_PACKETS_FIELD_NPC_POOL_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_NPC_POOL_PACKET_H_

#include <cstdint>

#include "game/field/move_path.h"
#include "game/npc/npc.h"
#include "net/packet.h"

namespace lonems::net::packets::npc_pool {

// CNpcPool::OnPacket 0xB6CD70 -> CNpcPool::DecodeInitPacket 0xB6CB50
[[nodiscard]] OutPacket NpcEnterField(const game::npc::Npc& npc);

// CNpcPool::OnNpcEnterFieldForQuickMove 0xB6CD50, then CUIQuickMove talks
[[nodiscard]] OutPacket NpcEnterFieldForQuickMove(const game::npc::Npc& npc);

// CNpcPool::OnNpcLeaveField 0xB6C790
[[nodiscard]] OutPacket NpcLeaveField(uint32_t object_id);

// CNpcPool::OnNpcChangeController 0xB6CB10. Template and Init are always sent
[[nodiscard]] OutPacket NpcChangeController(const game::npc::Npc& npc,
                                            bool local);

// CNpc::OnMove 0xB65E20, the CP 664 body relayed to the other clients
[[nodiscard]] OutPacket NpcMove(const game::npc::Npc& npc, int8_t action,
                                int8_t chat, uint32_t duration,
                                const game::field::MovePath* path);

}  // namespace lonems::net::packets::npc_pool

#endif  // LONEMS_NET_PACKETS_FIELD_NPC_POOL_PACKET_H_
