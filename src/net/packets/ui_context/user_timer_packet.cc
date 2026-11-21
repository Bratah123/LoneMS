#include "net/packets/ui_context/user_timer_packet.h"

#include <cstdint>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::ui_context {

OutPacket UserTimerInfo(const uint32_t timer_type, const uint32_t state,
                        const uint32_t remain_ms, const uint32_t sleep_ms,
                        const uint32_t init_remain_ms) {
  OutPacket packet(opcode::Server::kUserTimerInfo);
  packet.Encode4(timer_type);
  packet.Encode4(state);
  packet.Encode4(remain_ms);
  packet.Encode4(sleep_ms);
  packet.Encode4(init_remain_ms);
  return packet;
}

}  // namespace lonems::net::packets::ui_context
