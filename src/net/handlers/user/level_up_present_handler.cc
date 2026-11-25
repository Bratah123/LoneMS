#include <cstdint>

#include "game/character/character_data.h"
#include "game/skill/beast_tamer/beast_tamer_extras.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/user/level_up_present_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CUILevelUpIncentivePopUp::SendIncentiveRequest 0x1056D20: u16 step
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kLevelUpIncentiveRequest) {
  const uint16_t step = packet.Decode2();
  if (!game::skill::IsLevelUpIncentiveJob(
          client.character_data().character_stat().job)) {
    util::LogWarn("[BeastTamer] {} CP 924 from a job with no window",
                  client.character_id());
    return;
  }
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[BeastTamer] {} CP 924 malformed", client.character_id());
    client.socket().SendPacket(net::packets::user::LevelUpPresentReset());
    return;
  }
  game::skill::ClaimLevelUpPresent(client, step);
}

}  // namespace lonems::server
