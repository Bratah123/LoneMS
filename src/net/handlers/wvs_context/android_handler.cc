#include <chrono>
#include <cstdint>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/companion/user_android.h"
#include "user/user.h"

namespace lonems::server {

// CWvsContext::SendAndroidEmotionChange 0x16DAD00. The duration is always -1
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kAndroidEmotion) {
  const auto emotion = static_cast<int32_t>(packet.Decode4());
  static_cast<void>(packet.Decode4());
  if (packet.failed() || client.field() == nullptr) {
    return;
  }
  client.android().OnAndroidEmotion(emotion, std::chrono::steady_clock::now());
}

}  // namespace lonems::server
