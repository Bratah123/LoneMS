#ifndef LONEMS_NET_PACKETS_UI_CONTEXT_USER_TIMER_PACKET_H_
#define LONEMS_NET_PACKETS_UI_CONTEXT_USER_TIMER_PACKET_H_

#include <cstdint>

#include "net/packet.h"

namespace lonems::net::packets::ui_context {

// LP 1147 CUIContext::OnUserTimerInfo 0xE37D80
[[nodiscard]] OutPacket UserTimerInfo(uint32_t timer_type, uint32_t state,
                                      uint32_t remain_ms, uint32_t sleep_ms,
                                      uint32_t init_remain_ms);

}  // namespace lonems::net::packets::ui_context

#endif  // LONEMS_NET_PACKETS_UI_CONTEXT_USER_TIMER_PACKET_H_
