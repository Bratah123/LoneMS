#include <cstdint>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/combat/user_combat.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CWvsContext::UI_CloseBuffProtector 0x16A2A30: u32 update time, on Yes
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserProtectBuffOnDieItemRequest) {
  [[maybe_unused]] const uint32_t update_time = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[Channel] {} buff protector request malformed",
                  client.character_id());
    return;
  }
  client.combat().OnProtectBuffOnDieItemRequest();
}

}  // namespace lonems::server
