#include <chrono>
#include <cstdint>
#include <optional>

#include "game/constants/item/trunk_constants.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/channel/trunk.h"
#include "user/inventory/user_trunk.h"
#include "user/user.h"
#include "util/log.h"
#include "world/trunk/trunk.h"

namespace lonems::server {

using game::constants::TrunkRequest;

// CTrunkDlg::SendGetItemRequest 0xDA19C0 and its CP 139 siblings
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserTrunkRequest) {
  const uint8_t mode = packet.Decode1();
  const auto now = std::chrono::steady_clock::now();
  std::optional<user::TrunkReply> reply;
  switch (static_cast<TrunkRequest>(mode)) {
    case TrunkRequest::kGetItem: {
      const uint8_t type = packet.Decode1();
      const uint8_t index = packet.Decode1();
      if (packet.failed() || packet.remaining() != 0) {
        break;
      }
      reply = client.trunk().OnTrunkGet(type, index, now);
      SaveTrunkMove(server, client, reply);
      return;
    }
    case TrunkRequest::kPutItem: {
      world::trunk::TrunkPutRequest request;
      request.slot = static_cast<int16_t>(packet.Decode2());
      request.item_id = static_cast<int32_t>(packet.Decode4());
      request.count = packet.Decode2();
      if (packet.failed() || packet.remaining() != 0) {
        break;
      }
      reply = client.trunk().OnTrunkPut(request, now);
      SaveTrunkMove(server, client, reply);
      return;
    }
    case TrunkRequest::kSortItem:
      if (packet.remaining() != 0) {
        break;
      }
      reply = client.trunk().OnTrunkSort(now);
      SaveTrunkMove(server, client, reply);
      return;
    case TrunkRequest::kMoney: {
      const auto amount = static_cast<int64_t>(packet.Decode8());
      if (packet.failed() || packet.remaining() != 0) {
        break;
      }
      reply = client.trunk().OnTrunkMoney(amount, now);
      SaveTrunkMove(server, client, reply);
      return;
    }
    case TrunkRequest::kCloseDialog:
      client.trunk().CloseTrunk();
      return;
  }
  util::LogDebug("[Trunk] {} sent a bad CP 139 (mode {}, {} bytes)",
                 client.character_id(), mode, packet.remaining());
}

}  // namespace lonems::server
