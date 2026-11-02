#include <chrono>
#include <cstdint>

#include "game/skill/explorer/magician/cleric.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CUserLocal::HandleUpKeyDown 0x14DA2A0, sent with no exclusive lock
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserCreateHolidomRequest) {
  game::skill::HolidomRequest request;
  request.field_key = packet.Decode1();
  request.area_id = packet.Decode4();
  request.skill_id = static_cast<int32_t>(packet.Decode4());
  request.point.x = static_cast<int16_t>(packet.Decode2());
  request.point.y = static_cast<int16_t>(packet.Decode2());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[{}] {} Holy Fountain use refused: malformed", server.name(),
                  client.character_id());
    return;
  }
  game::skill::OnUserCreateHolidom(client, request,
                                   std::chrono::steady_clock::now());
}

}  // namespace lonems::server
