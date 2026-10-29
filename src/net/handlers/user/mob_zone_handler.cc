#include <cstdint>

#include "game/field/field.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/user/user_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"

namespace lonems::server {

// CUserLocal::SendMobZoneStateChangeRequest 0x149CA90, always answered
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserRequestChangeMobZoneState) {
  game::field::MobZoneStateRequest request;
  request.mob_id = packet.Decode4();
  request.x = static_cast<int32_t>(packet.Decode4());
  request.y = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  if (game::field::Field* field = client.field()) {
    field->OnUserRequestChangeMobZoneState(client, request);
  }
  client.socket().SendPacket(
      net::packets::user::UserSeverAckMobZoneStateChange());
}

}  // namespace lonems::server
