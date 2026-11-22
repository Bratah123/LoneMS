#include "net/packets/field/reactor_pool_packet.h"

#include <cstdint>

#include "game/field/pool/reactor_pool.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::reactor_pool {

namespace {

// OnReactorChangeState 0xC1BE70 sets REACTOR tStateEnd to now + 100 ms x this
constexpr int8_t kStateEndNow = 0;

}  // namespace

OutPacket ReactorEnterField(const game::field::Reactor& reactor) {
  OutPacket packet(opcode::Server::kReactorEnterField);
  packet.Encode4(reactor.object_id);
  packet.Encode4(
      static_cast<uint32_t>(reactor.reactor_template->template_id()));
  packet.Encode1(static_cast<uint8_t>(reactor.state));
  packet.Encode2(static_cast<uint16_t>(reactor.x));
  packet.Encode2(static_cast<uint16_t>(reactor.y));
  packet.Encode1(reactor.flip ? 1 : 0);
  packet.EncodeStr(reactor.name);
  return packet;
}

OutPacket ReactorChangeState(const game::field::Reactor& reactor,
                             const uint16_t delay,
                             const int8_t proper_event_index) {
  OutPacket packet(opcode::Server::kReactorChangeState);
  packet.Encode4(reactor.object_id);
  packet.Encode1(static_cast<uint8_t>(reactor.state));
  packet.Encode2(static_cast<uint16_t>(reactor.x));
  packet.Encode2(static_cast<uint16_t>(reactor.y));
  packet.Encode2(delay);
  packet.Encode1(static_cast<uint8_t>(proper_event_index));
  packet.Encode1(static_cast<uint8_t>(kStateEndNow));
  return packet;
}

OutPacket ReactorLeaveField(const game::field::Reactor& reactor) {
  OutPacket packet(opcode::Server::kReactorLeaveField);
  packet.Encode4(reactor.object_id);
  packet.Encode1(static_cast<uint8_t>(reactor.state));
  packet.Encode2(static_cast<uint16_t>(reactor.x));
  packet.Encode2(static_cast<uint16_t>(reactor.y));
  return packet;
}

OutPacket ReactorResetState(const game::field::Reactor& reactor) {
  OutPacket packet(opcode::Server::kReactorResetState);
  packet.Encode4(reactor.object_id);
  return packet;
}

}  // namespace lonems::net::packets::reactor_pool
