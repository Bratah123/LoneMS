#include <cstdint>
#include <utility>

#include "game/constants/instance/defense_constants.h"
#include "game/field/field.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"

namespace lonems::server {

// CField_Defense::Update 0x7E7940, CUIFieldItem::OnMouseButton 0xF7F350
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kDefenseGameRequest) {
  game::field::Field* field = client.field();
  const uint32_t type = packet.Decode4();
  if (field == nullptr || packet.failed() ||
      type !=
          std::to_underlying(game::constants::DefenseGameRequestType::kBuy)) {
    return;
  }
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  field->OnDefenseBuy(client, item_id, game::field::FieldClock::now());
}

}  // namespace lonems::server
