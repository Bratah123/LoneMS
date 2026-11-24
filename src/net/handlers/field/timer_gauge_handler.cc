#include "game/field/field.h"
#include "game/field/field_state.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kTimerGaugeTimeout) {
  if (packet.failed() || packet.remaining() != 0) {
    util::LogDebug("[{}] {} timer gauge timeout refused: malformed",
                   server.name(), client.character_id());
    return;
  }
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  field->OnTimerGaugeTimeout(client, game::field::FieldClock::now());
}

}
