#include <chrono>
#include <cstdint>
#include <optional>

#include "game/field/field.h"
#include "game/field/pool/drop_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "server/channel/user_drop.h"
#include "user/inventory/user_inventory.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CWvsContext::SendDropMoneyRequest 0x16F6D40: u32 time, u32 amount, exclusive
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserDropMoneyRequest) {
  static_cast<void>(packet.Decode4());
  const auto amount = static_cast<int32_t>(packet.Decode4());
  if (client.inventory().TakeMoneyToDrop(packet.failed() ? 0 : amount,
                                         std::chrono::steady_clock::now())) {
    DropAfterSave(server, client, std::nullopt, amount);
  }
}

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
    client.inventory().RefusePickUp(std::nullopt);
    return;
  }
  if (const std::optional<int32_t> run = field->OnDropPickUp(
          client, request, std::chrono::steady_clock::now());
      run && !RunItemScript(server, client, kNoItemPosition, *run)) {
    util::LogWarn("[{}] {} picked up item {}, whose script did not start",
                  server.name(), client.character_id(), *run);
  }
}

}  // namespace lonems::server
