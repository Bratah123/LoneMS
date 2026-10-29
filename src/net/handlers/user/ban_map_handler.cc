#include <cstdint>

#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CUserLocal::SendBanMapByMobRequest 0x149A480: the touched mob's template
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserBanMapByMob) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const auto template_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[Channel] {} ban map request malformed",
                  client.character_id());
    return;
  }
  if (!field->OnUserBanMapByMob(client, template_id)) {
    util::LogDebug("[Field {}] {} ban by mob {} refused: no such mob in reach",
                   field->field_id(), client.character_id(), template_id);
    return;
  }
  server.field_manager().RunPendingWarps(game::field::FieldClock::now());
}

}  // namespace lonems::server
