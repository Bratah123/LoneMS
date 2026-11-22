#ifndef LONEMS_NET_PACKETS_FIELD_REACTOR_POOL_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_REACTOR_POOL_PACKET_H_

#include <cstdint>

#include "game/field/pool/reactor_pool.h"
#include "net/packet.h"

namespace lonems::net::packets::reactor_pool {

// CReactorPool::OnReactorEnterField 0xC219F0
[[nodiscard]] OutPacket ReactorEnterField(const game::field::Reactor& reactor);

// CReactorPool::OnReactorChangeState 0xC1BE70. Plays the event's hit in delay
[[nodiscard]] OutPacket ReactorChangeState(const game::field::Reactor& reactor,
                                           uint16_t delay,
                                           int8_t proper_event_index);

// CReactorPool::OnReactorLeaveField 0xC1BFB0. Gone 400 ms later, or after a hit
[[nodiscard]] OutPacket ReactorLeaveField(const game::field::Reactor& reactor);

// CReactorPool::OnReactorResetState 0xC20B50: u32 id only, back to state 0
[[nodiscard]] OutPacket ReactorResetState(const game::field::Reactor& reactor);

}  // namespace lonems::net::packets::reactor_pool

#endif  // LONEMS_NET_PACKETS_FIELD_REACTOR_POOL_PACKET_H_
