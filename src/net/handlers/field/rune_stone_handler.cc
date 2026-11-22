#include <chrono>
#include <cstdint>
#include <optional>

#include "game/rune_stone/rune_stone.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/field/user_rune_stone.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CRuneStoneMgrForClient::FindRuneStone 0xC3B140, exclusive until LP 636
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kRuneStoneUseReq) {
  const auto index = static_cast<int32_t>(packet.Decode4());
  const auto type = static_cast<int32_t>(packet.Decode4());
  std::optional<game::rune_stone::RuneStoneUseRequest> request;
  if (!packet.failed() && packet.remaining() == 0) {
    request =
        game::rune_stone::RuneStoneUseRequest{.index = index, .type = type};
  } else {
    util::LogWarn("[{}] {} rune use request malformed", server.name(),
                  client.character_id());
  }
  client.rune_stone().OnRuneStoneUseRequest(request,
                                            std::chrono::steady_clock::now());
}

// KeyInput 0xC3A700 sends 1, ResetRuneStoneActionAndSendFailPacket 0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kRuneStoneSkillReq) {
  const uint8_t success = packet.Decode1();
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[{}] {} rune prompt result malformed", server.name(),
                  client.character_id());
    return;
  }
  client.rune_stone().OnRuneStoneSkillRequest(success != 0,
                                              std::chrono::steady_clock::now());
}

}  // namespace lonems::server
