#ifndef LONEMS_NET_PACKETS_FIELD_OPEN_GATE_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_OPEN_GATE_PACKET_H_

#include <cstdint>

#include "game/field/pool/open_gate_pool.h"
#include "net/packet.h"

namespace lonems::net::packets::open_gate {

// LP 851, COpenGatePool::OnOpenGateCreated 0xBA2480
[[nodiscard]] OutPacket OpenGateCreated(const game::field::OpenGate& gate,
                                        game::field::OpenGateEnterType enter);
// LP 852, COpenGatePool::OnOpenGateRemoved 0xBA2DA0
[[nodiscard]] OutPacket OpenGateRemoved(uint32_t owner_id,
                                        game::field::OpenGateSlot slot,
                                        game::field::OpenGateRemoveType remove);

}  // namespace lonems::net::packets::open_gate

#endif  // LONEMS_NET_PACKETS_FIELD_OPEN_GATE_PACKET_H_
