#include <cstdint>

#include "game/field/field.h"
#include "game/field/field_state.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"

namespace lonems::server {

// CUserLocal::TryRegisterTeleport 0x14D0C40. The client expects no reply
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserPortalTeleportRequest) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  game::field::PortalTeleportRequest request;
  request.field_key = packet.Decode1();
  request.portal_name = packet.DecodeStr();
  request.position.x = static_cast<int16_t>(packet.Decode2());
  request.position.y = static_cast<int16_t>(packet.Decode2());
  request.target_position.x = static_cast<int16_t>(packet.Decode2());
  request.target_position.y = static_cast<int16_t>(packet.Decode2());
  if (packet.failed()) {
    return;
  }
  [[maybe_unused]] const bool moved =
      field->OnUserPortalTeleport(client, request);
}

}  // namespace lonems::server
