#include <chrono>
#include <cstdint>

#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/field/field_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"
#include "world/channel.h"

namespace lonems::server {

// CField::SendTransferFreeMarketRequest 0x78F940: u8 channel, u32 field, time
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserTransferFreeMarketRequest) {
  const uint8_t channel_id = packet.Decode1();
  const auto field_id = static_cast<int32_t>(packet.Decode4());
  static_cast<void>(packet.Decode4());
  if (packet.failed()) {
    client.socket().Close();
    return;
  }
  const TransferChannelResult result = server.TransferFreeMarket(
      client, channel_id, field_id, std::chrono::steady_clock::now());
  if (result == TransferChannelResult::kMigrated) {
    return;
  }
  if (result == TransferChannelResult::kRefused) {
    util::LogInfo(
        "[{}] Free Market move of character {} to field {} on channel {} "
        "refused.",
        server.name(), client.character_id(), field_id, channel_id);
  }
  if (channel_id == server.channel().channel_id()) {
    client.socket().SendPacket(net::packets::field::TransferFieldReqIgnored(
        net::packets::field::TransferFieldReqIgnoredCode::kCannotGoThere));
    return;
  }
  client.socket().SendPacket(net::packets::field::TransferChannelReqIgnored(
      net::packets::field::TransferChannelReqIgnoredCode::
          kCannotMoveToChannel));
}

}  // namespace lonems::server
