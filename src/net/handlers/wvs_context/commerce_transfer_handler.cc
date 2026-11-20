#include <cstdint>

#include "game/commerce/option_transfer.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"

namespace lonems::server {

// SendCommerciEquipUpgradeRequest 0x1021420, exclusive. LP 578 type 63 answers
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kCommerciEquipUpgradeRequest) {
  static_cast<void>(packet.Decode4());
  const auto from_position = static_cast<int16_t>(packet.Decode2());
  const auto to_position = static_cast<int16_t>(packet.Decode2());
  const auto anvil_item_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    game::commerce::OnCommerciEquipUpgradeRequest(client, 0, 0, 0);
    return;
  }
  game::commerce::OnCommerciEquipUpgradeRequest(client, from_position,
                                                to_position, anvil_item_id);
}

}  // namespace lonems::server
