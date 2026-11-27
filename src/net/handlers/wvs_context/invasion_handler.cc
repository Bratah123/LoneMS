#include <chrono>
#include <cstdint>
#include <string_view>

#include "game/field/party_quest/kritias_invasion.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/invasion_support_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CUIInvasionSupportSetting::OnButtonClicked 0x100ADC0: u8 setting, str text
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kInvasionSettingRequest) {
  const uint8_t index = packet.Decode1();
  const std::string_view text = packet.DecodeStr();
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[{}] Character {} sent a malformed CP 554", server.name(),
                  client.character_id());
    return;
  }
  if (!game::field::ApplyInvasionSetting(client, index, text,
                                         std::chrono::steady_clock::now())) {
    util::LogInfo("[Kritias] Character {} setting {} refused",
                  client.character_id(), index);
  }
  client.socket().SendPacket(
      net::packets::invasion::InvasionSupportSettingRefresh());
}

}  // namespace lonems::server
