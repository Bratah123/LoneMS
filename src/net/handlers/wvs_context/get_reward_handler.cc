#include <cstdint>

#include "game/item/piece_item.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

using net::packets::wvs_context::GetRewardResultCode;

// CTabCollectPiece::GetReward 0xF89D80: u32 update_time, u32 reward_item_id
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGetRewardRequest) {
  static_cast<void>(packet.Decode4());
  const auto reward_item_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[{}] Character {} sent a malformed CP 434", server.name(),
                  client.character_id());
    client.socket().SendPacket(net::packets::wvs_context::GetRewardResult(
        GetRewardResultCode::kFail, 0));
    return;
  }
  const bool exchanged = game::item::ExchangePieceItems(client, reward_item_id);
  client.socket().SendPacket(net::packets::wvs_context::GetRewardResult(
      exchanged ? GetRewardResultCode::kSuccess : GetRewardResultCode::kFail,
      reward_item_id));
}

}  // namespace lonems::server
