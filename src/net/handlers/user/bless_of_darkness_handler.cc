#include <chrono>

#include "game/skill/heroes/luminous/luminous.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"

namespace lonems::server {

// CUserLocal::RequestSetBlessOfDarkness 0x1491F50 sends an empty body
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kRequestSetBlessOfDarkness) {
  if (packet.failed() || packet.remaining() != 0) {
    return;
  }
  game::skill::OnRequestSetBlessOfDarkness(client,
                                           std::chrono::steady_clock::now());
}

}  // namespace lonems::server
