#include <cstdint>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/combat/user_combat.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CUserLocal::RequestUpgradeTombEffect 0x1499430: u32 5510000, u32 x, u32 y
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserUpgradeTombEffect) {
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  const auto x = static_cast<int32_t>(packet.Decode4());
  const auto y = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[Channel] {} tomb effect request malformed",
                  client.character_id());
    return;
  }
  client.combat().OnUpgradeTombEffectRequest(item_id, x, y);
}

}  // namespace lonems::server
