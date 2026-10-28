#include <cstdint>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CWvsContext::SendSkillUpRequest 0x16DA630: update time, skill id, count
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSkillUpRequest) {
  static_cast<void>(packet.Decode4());
  const auto skill_id = static_cast<int32_t>(packet.Decode4());
  const auto count = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[{}] {} sent a malformed skill up request", server.name(),
                  client.character_id());
    client.socket().SendPacket(
        net::packets::wvs_context::ChangeSkillRecordResult({}, true, false));
    return;
  }
  client.OnSkillUpRequest(skill_id, count);
}

// Empty, from OnTemporaryStatSet 0x16F0B50 and Reset 0x16D3660. No reply
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserCalcDamageStatSetRequest) {
  if (packet.remaining() != 0) {
    util::LogWarn("[{}] {} sent a calc damage stat request with a body",
                  server.name(), client.character_id());
  }
}

}  // namespace lonems::server
