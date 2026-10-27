#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/channel/event_list.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"

namespace lonems::server {

// CWvsContext::SendRequestLoadEventList 0x166F470 sends the opcode alone
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kRequestEventList) {
  if (packet.remaining() != 0) {
    util::LogWarn("[{}] Character {} sent {} bytes after CP 456", server.name(),
                  client.character_id(), packet.remaining());
    return;
  }
  SendEventList(client.socket(), util::NowUnixMillis());
}

}  // namespace lonems::server
