#include <cstdint>
#include <utility>

#include "game/constants/social/mini_room_constants.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/channel/mini_room/shop/entrusted_shop.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

using game::constants::StoreBankRequest;

// CStoreBankDlg::SetRet 0xD3B060 and its CP 141 siblings
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserStoreBankRequest) {
  const uint8_t request = packet.Decode1();
  if (packet.failed() ||
      (request != std::to_underlying(StoreBankRequest::kCalculateFee) &&
       request != std::to_underlying(StoreBankRequest::kGetAll) &&
       request != std::to_underlying(StoreBankRequest::kClose))) {
    util::LogDebug("[MiniRoom] {} sent a bad CP 141 ({})",
                   client.character_id(), request);
    return;
  }
  OnStoreBankRequest(server, client, static_cast<StoreBankRequest>(request));
}

}  // namespace lonems::server
