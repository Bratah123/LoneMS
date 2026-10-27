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

// CP 90 sender 0x16A24B0: u32 update time, u8
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserMigrateToCashShopRequest) {
  static_cast<void>(packet.Decode4());
  static_cast<void>(packet.Decode1());
  if (packet.failed()) {
    client.socket().Close();
    return;
  }
  const TransferChannelResult result =
      server.MigrateToCashShop(client, std::chrono::steady_clock::now());
  if (result == TransferChannelResult::kMigrated) {
    return;
  }
  if (result == TransferChannelResult::kRefused) {
    util::LogInfo("[{}] Cash shop entry of character {} refused.",
                  server.name(), client.character_id());
  }
  client.socket().SendPacket(net::packets::field::TransferChannelReqIgnored(
      net::packets::field::TransferChannelReqIgnoredCode::
          kCannotEnterCashShop));
}

}  // namespace lonems::server
