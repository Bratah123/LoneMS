#include <chrono>

#include "net/opcodes.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/social/user_guild.h"
#include "user/user.h"
#include "util/log.h"
#include "world/tower_rank/tower_rank.h"

namespace lonems::server {

// CWvsContext::UI_Open 0x16AFBC0 sends the opcode alone when UI 208 opens
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kTowerRankRequest) {
  if (packet.remaining() != 0) {
    util::LogWarn("[{}] Character {} sent {} bytes after CP 334", server.name(),
                  client.character_id(), packet.remaining());
    return;
  }
  const auto now = std::chrono::steady_clock::now();
  std::chrono::steady_clock::time_point& last =
      client.guild().last_tower_rank_request();
  if (now - last < world::tower_rank::kTowerRankRequestGap) {
    return;
  }
  last = now;
  server.OnTowerRankRequested(client);
}

}  // namespace lonems::server
