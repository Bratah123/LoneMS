#include <cstdint>

#include "game/item/item_mixer.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/inventory/user_item_use.h"
#include "user/user.h"

namespace lonems::server {

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserMixerRequest) {
  game::item::MixerRequest request;
  request.action = static_cast<game::item::MixerAction>(packet.Decode4());
  request.machine_position = static_cast<int32_t>(packet.Decode4());
  for (auto& slot : request.ingredients) {
    slot.tab = static_cast<game::inventory::InventoryType>(packet.Decode1());
    slot.position = static_cast<int16_t>(packet.Decode2());
  }
  if (packet.failed() || packet.remaining() != 0) {
    request.machine_position = 0;
  }
  client.item_use().OnMixerRequest(request, *server.shops());
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kPamsSongDialogResult) {
  // ShowPamsSongDialogAndSendResult 0x1676DC0 writes the modal's OK result
  constexpr uint8_t kPamsSongAccepted = 1;
  const uint8_t accepted = packet.Decode1();
  client.item_upgrade().OnPamsSongDialogResult(!packet.failed() &&
                                               packet.remaining() == 0 &&
                                               accepted == kPamsSongAccepted);
}

}  // namespace lonems::server
