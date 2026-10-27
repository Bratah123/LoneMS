#include <cstdint>

#include "game/reward_box/reward_box.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/reward_box_packet.h"
#include "server/channel/channel_server.h"
#include "server/channel/reward_box.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CUIRewardBox::OnButtonClicked 0x11B60C0: the entry with option 0, then u8
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kOnReward) {
  game::reward_box::RewardBoxItem item;
  item.Decode(packet, game::reward_box::kRewardBoxRequestOptions);
  const uint8_t mode = packet.Decode1();
  const bool known_mode =
      mode ==
          static_cast<uint8_t>(game::reward_box::RewardRequestMode::kAccept) ||
      mode ==
          static_cast<uint8_t>(game::reward_box::RewardRequestMode::kDecline);
  if (packet.failed() || packet.remaining() != 0 || !known_mode) {
    util::LogWarn("[{}] Character {} sent a malformed CP 919", server.name(),
                  client.character_id());
    client.socket().SendPacket(net::packets::wvs_context::RewardRetry());
    return;
  }
  OnRewardRequest(server, client, item.sn,
                  static_cast<game::reward_box::RewardRequestMode>(mode));
}

}  // namespace lonems::server
