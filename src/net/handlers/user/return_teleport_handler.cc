#include "game/field/field.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kReturnTeleportDebuff) {
  if (packet.failed() || packet.remaining() != 0) {
    util::LogDebug("[{}] {} return teleport done refused: malformed",
                   server.name(), client.character_id());
    return;
  }
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  static_cast<void>(
      field->OnReturnTeleportDone(client, game::field::FieldClock::now()));
}

}
