#include <chrono>
#include <cstdint>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"

namespace lonems::server {

// CWvsContext::SendStatChangeItemUseRequest 0x16ADC50: u16 position, u32 item
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserStatChangeItemUseRequest) {
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  client.OnStatChangeItemUseRequest(packet.failed() ? int16_t{0} : position,
                                    item_id, std::chrono::steady_clock::now());
}

}  // namespace lonems::server
