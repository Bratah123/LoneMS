#include <chrono>
#include <cstdint>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/user/gather_packet.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/profession/user_profession.h"
#include "user/user.h"

namespace lonems::server {

// CUserLocal::SendGatherRequest 0x149BDE0, exclusive: LP 635 on every path
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGatherRequest) {
  const uint32_t reactor_object_id = packet.Decode4();
  if (packet.failed() || client.field() == nullptr ||
      HasOpenConversation(server, client)) {
    client.socket().SendPacket(net::packets::gather::GatherRequestResult(
        reactor_object_id, net::packets::gather::GatherResult::kSilent));
    return;
  }
  client.profession().OnGatherRequest(reactor_object_id,
                                      std::chrono::steady_clock::now());
}

// CUserLocal::SendGatherRequest 0x149BDE0 with bEnd, on an end or a cancel
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGatherEndNotice) {
  const uint32_t reactor_object_id = packet.Decode4();
  if (packet.failed()) {
    return;
  }
  client.profession().OnGatherEnd(reactor_object_id,
                                  std::chrono::steady_clock::now());
}

}  // namespace lonems::server
