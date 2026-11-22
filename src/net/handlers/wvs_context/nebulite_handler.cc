#include <chrono>
#include <cstdint>

#include "game/item/nebulite.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CUIAlienStone_SendNebuliteMountRequest 0xDC8620, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kNebuliteSocketMountRequest) {
  static_cast<void>(packet.Decode4());
  const auto nebulite_position = static_cast<int16_t>(packet.Decode2());
  const auto nebulite_id = static_cast<int32_t>(packet.Decode4());
  const auto equip_position = static_cast<int32_t>(packet.Decode4());
  const uint32_t socket = packet.Decode4();
  const auto now = std::chrono::steady_clock::now();
  if (packet.failed()) {
    util::LogDebug("[Item] {} CP 168 truncated", client.character_id());
    client.item_upgrade().OnNebuliteMountRequest(0, 0, 0, 0, now);
    return;
  }
  client.item_upgrade().OnNebuliteMountRequest(nebulite_position, nebulite_id,
                                               equip_position, socket, now);
}

// CUIAlienSocketCreator 0xDC3D70 and CUIEgoEquip 0xE9AF90, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kNebuliteSocketCreateRequest) {
  const uint32_t unknown_socket_create_dialog_value = packet.Decode4();
  const auto creator_position = static_cast<int16_t>(packet.Decode2());
  const auto creator_id = static_cast<int32_t>(packet.Decode4());
  const auto equip_position = static_cast<int32_t>(packet.Decode4());
  static_cast<void>(packet.Decode4());
  const auto now = std::chrono::steady_clock::now();
  if (packet.failed()) {
    util::LogDebug("[Item] {} CP 169 truncated ({})", client.character_id(),
                   unknown_socket_create_dialog_value);
    client.item_upgrade().OnSocketCreateRequest(0, 0, 0, now);
    return;
  }
  client.item_upgrade().OnSocketCreateRequest(creator_position, creator_id,
                                              equip_position, now);
}

// CUIAlienSocketCreator_Update 0xDC22D0 after the gauge: u32 echoed result
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kNebuliteSocketCreateResultAck) {
  client.item_upgrade().OnSocketCreateResultAck();
}

// CUINebuliteFusion_SendFusionRequest 0xDC2BF0, not exclusive
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kNebuliteFusionRequest) {
  static_cast<void>(packet.Decode4());
  game::item::NebuliteFusionRequest request;
  request.first_id = static_cast<int32_t>(packet.Decode4());
  request.first_position = static_cast<int16_t>(packet.Decode2());
  request.second_id = static_cast<int32_t>(packet.Decode4());
  request.second_position = static_cast<int16_t>(packet.Decode2());
  request.money = packet.Decode4();
  request.tickets = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    util::LogDebug("[Item] {} CP 171 truncated", client.character_id());
    request = {};
  }
  client.item_upgrade().OnNebuliteFusionRequest(
      request, std::chrono::steady_clock::now());
}

}  // namespace lonems::server
