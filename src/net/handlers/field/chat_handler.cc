#include <chrono>
#include <cstdint>
#include <string_view>

#include "command/command.h"
#include "game/chat/chat.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/time.h"

namespace lonems::server {

// CField::SendChatMsg 0x7AAD10: u32 update time, str text, u8 only balloon
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserChat) {
  [[maybe_unused]] const uint32_t update_time = packet.Decode4();
  const std::string_view text = packet.DecodeStr();
  const bool only_balloon = packet.Decode1() != 0;
  if (packet.failed() || client.field() == nullptr) {
    return;
  }
  if (command::TryRun(server, client, text)) {
    return;
  }
  [[maybe_unused]] const bool shown =
      game::chat::UserChat(client, text, only_balloon, util::NowUnixMillis(),
                           std::chrono::steady_clock::now());
}

}  // namespace lonems::server
