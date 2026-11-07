#include <cstdint>

#include "game/skill/resistance/wild_hunter/wild_hunter.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"

namespace lonems::server {

// CUIJaguarManagement::OnButtonSelect 0x102E020: m_nCurJaguar, m_nSelect
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserJaguarChangeRequest) {
  const auto from = static_cast<int32_t>(packet.Decode4());
  const auto to = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    return;
  }
  game::skill::OnJaguarChangeRequest(client, from, to);
}

}  // namespace lonems::server
