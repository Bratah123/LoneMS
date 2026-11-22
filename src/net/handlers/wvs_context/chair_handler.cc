#include <chrono>
#include <cstdint>
#include <string>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/look/user_look.h"
#include "user/user.h"

namespace lonems::server {

// HandleXKeyDown 0x14CF480 seat, SendGetUpFromChairRequest 0x167A600 -1
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSitRequest) {
  const auto field_seat_id = static_cast<int16_t>(packet.Decode2());
  if (packet.failed()) {
    return;
  }
  client.look().OnSitRequest(field_seat_id);
}

// CWvsContext::TryRecovery 0x1684AA6 sends no body and reads no reply
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserStatChangeByPortableChairRequest) {
  if (packet.remaining() != 0) {
    return;
  }
  client.look().OnStatChangeByPortableChairRequest(
      std::chrono::steady_clock::now());
}

// CWvsContext::SendSitOnPortableChairRequest 0x16A4FE0
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserPortableChairSitRequest) {
  user::PortableChairSitRequest request;
  request.item_id = static_cast<int32_t>(packet.Decode4());
  request.position = static_cast<int32_t>(packet.Decode4());
  request.in_bag = packet.Decode1() != 0;
  request.has_message = packet.Decode4() != 0;
  if (request.has_message) {
    request.message = std::string(packet.DecodeStr());
  }
  request.rand_effect = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  client.look().OnPortableChairSitRequest(request,
                                          std::chrono::steady_clock::now());
}

}  // namespace lonems::server
