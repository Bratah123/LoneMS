#include <chrono>
#include <cstdint>

#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/field/field_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CField::SendTransferChannelRequest 0x78F580: u8 channel, u32 update time
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserTransferChannelRequest) {
  const uint8_t channel_id = packet.Decode1();
  static_cast<void>(packet.Decode4());
  if (packet.failed()) {
    client.socket().Close();
    return;
  }
  const TransferChannelResult result = server.TransferChannel(
      client, channel_id, std::chrono::steady_clock::now());
  if (result == TransferChannelResult::kMigrated) {
    return;
  }
  if (result == TransferChannelResult::kRefused) {
    util::LogInfo("[{}] Channel change of character {} to {} refused.",
                  server.name(), client.character_id(), channel_id);
  }
  client.socket().SendPacket(net::packets::field::TransferChannelReqIgnored(
      net::packets::field::TransferChannelReqIgnoredCode::
          kCannotMoveToChannel));
}

}  // namespace lonems::server
