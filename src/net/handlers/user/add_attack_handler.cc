#include <chrono>
#include <cstdint>

#include "game/combat/add_attack.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CAddAttackAfterSkill::ResetAddSkill 0x4A6CF0: u32 parent, not exclusive
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kAddAttackReset) {
  const auto skill_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[User] {} CP 458 malformed", client.character_id());
    return;
  }
  game::combat::ResetAddAttack(client, skill_id,
                               std::chrono::steady_clock::now());
}

}  // namespace lonems::server
