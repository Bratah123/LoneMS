#include <chrono>
#include <cstdint>
#include <optional>

#include "game/field/field.h"
#include "game/field/pool/drop_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// KMST CWvsContext::SendDropPickUpRequest, the window check trailer is unread
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kDropPickUpRequest) {
  game::field::DropPickUpRequest request;
  request.field_key = packet.Decode1();
  request.update_time = static_cast<int32_t>(packet.Decode4());
  request.x = static_cast<int16_t>(packet.Decode2());
  request.y = static_cast<int16_t>(packet.Decode2());
  request.drop_id = packet.Decode4();
  request.crc = packet.Decode4();
  game::field::Field* field = client.field();
  if (packet.failed() || field == nullptr) {
    util::LogWarn("[{}] Refused a malformed or fieldless pickup from {}.",
                  server.name(), client.character_id());
    client.RefusePickUp(std::nullopt);
    return;
  }
  field->OnDropPickUp(client, request, std::chrono::steady_clock::now());
}

}  // namespace lonems::server
