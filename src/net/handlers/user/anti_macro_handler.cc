#include <chrono>
#include <string_view>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/anti_macro/user_anti_macro.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CUIAntiMacro::OnButtonClicked 0xE76940 and SetRet 0xE767B0: str answer
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserAntiMacroQuestionResult) {
  if (!client.anti_macro().test().active()) {
    util::LogDebug("[AntiMacro] {} CP 444 with no open test dropped",
                   client.character_id());
    return;
  }
  const std::string_view answer = packet.DecodeStr();
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[AntiMacro] {} CP 444 malformed", client.character_id());
    return;
  }
  client.anti_macro().AnswerAntiMacro(answer, std::chrono::steady_clock::now());
}

// CUIAntiMacro::OnButtonClicked 0xE76A19: no body
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserAntiMacroRefreshRequest) {
  if (packet.remaining() != 0) {
    util::LogWarn("[AntiMacro] {} CP 251 malformed", client.character_id());
    return;
  }
  client.anti_macro().RefreshAntiMacro();
}

}  // namespace lonems::server
