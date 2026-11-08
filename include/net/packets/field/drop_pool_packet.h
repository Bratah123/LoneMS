#ifndef LONEMS_NET_PACKETS_FIELD_DROP_POOL_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_DROP_POOL_PACKET_H_

#include <chrono>
#include <cstdint>

#include "game/field/pool/drop_pool.h"
#include "net/packet.h"

namespace lonems::net::packets::drop_pool {

// CDropPool::OnDropEnterField 0x6F83A0
[[nodiscard]] OutPacket DropEnterField(const game::field::Drop& drop,
                                       game::field::DropEnterType enter_type,
                                       int32_t delay_millis);
// CDropPool::OnDropLeaveField 0x6F1B60, the u16 delay only for kExplode
[[nodiscard]] OutPacket DropLeaveField(game::field::ObjectId drop_id,
                                       game::field::DropLeaveType leave_type,
                                       uint32_t picker_id, uint32_t pet_index,
                                       std::chrono::milliseconds explode_delay);

}  // namespace lonems::net::packets::drop_pool

#endif  // LONEMS_NET_PACKETS_FIELD_DROP_POOL_PACKET_H_
