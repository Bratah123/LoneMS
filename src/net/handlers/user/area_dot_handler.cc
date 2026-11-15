#include <chrono>

#include "game/skill/area_dot_request.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// TryDoingMagicAttack 0x14FAE10 (Ignite) and sub_149E800 after an attack
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserCreateAreaDotRequest) {
  if (client.field() == nullptr) {
    return;
  }
  game::skill::CreateAreaDotRequest request;
  if (!request.Decode(packet)) {
    util::LogWarn("[{}] {} area dot refused: malformed or over the rect cap",
                  server.name(), client.character_id());
    return;
  }
  game::skill::OnUserCreateAreaDotRequest(client, request,
                                          std::chrono::steady_clock::now());
}

}  // namespace lonems::server
