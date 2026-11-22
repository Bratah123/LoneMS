#include <chrono>

#include "game/combat/combat.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/combat/user_skills.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// No CP 474 sender sets ExclRequestSent, so nothing answers it
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kDemonsFuryStateRequest) {
  game::combat::RepeatSkillStateRequest request;
  if (!request.Decode(packet)) {
    util::LogWarn("[{}] {} repeat skill state (skill {}) malformed",
                  server.name(), client.character_id(), request.skill_id);
    return;
  }
  client.skills().OnRepeatSkillStateRequest(request,
                                            std::chrono::steady_clock::now());
}

}  // namespace lonems::server
