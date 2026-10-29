#ifndef LONEMS_NET_PACKETS_FIELD_REACTOR_POOL_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_REACTOR_POOL_PACKET_H_

#include <cstdint>

#include "game/field/pool/reactor_pool.h"
#include "net/packet.h"

namespace lonems::net::packets::reactor_pool {

// CReactorPool::OnReactorEnterField 0xC219F0
[[nodiscard]] OutPacket ReactorEnterField(const game::field::Reactor& reactor);

// CReactorPool::OnReactorChangeState 0xC1BE70. The client plays the hit of
// proper_event_index after delay ms
[[nodiscard]] OutPacket ReactorChangeState(const game::field::Reactor& reactor,
                                           uint16_t delay,
                                           int8_t proper_event_index);

// CReactorPool::OnReactorLeaveField 0xC1BFB0. Plays the state, then removes it
[[nodiscard]] OutPacket ReactorLeaveField(const game::field::Reactor& reactor);

}  // namespace lonems::net::packets::reactor_pool

#endif  // LONEMS_NET_PACKETS_FIELD_REACTOR_POOL_PACKET_H_
