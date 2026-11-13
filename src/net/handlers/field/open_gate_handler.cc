#include <cstdint>
#include <optional>
#include <utility>

#include "game/field/field_state.h"
#include "game/field/pool/open_gate_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// COpenGatePool::TryEnterOpenGate 0xBA21A2: owner, the source gate, its slot
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kEnterOpenGateRequest) {
  const uint32_t owner_id = packet.Decode4();
  const auto x = static_cast<int16_t>(packet.Decode2());
  const auto y = static_cast<int16_t>(packet.Decode2());
  const uint8_t from = packet.Decode1();
  if (packet.failed() || packet.remaining() != 0 ||
      from > std::to_underlying(game::field::OpenGateSlot::kGate1)) {
    util::LogWarn("[{}] {} open gate request malformed", server.name(),
                  client.character_id());
    client.socket().SendPacket(net::packets::wvs_context::StatChanged(
        client.character_data(), 0,
        net::packets::wvs_context::StatChangedExtra{
            .excl_request_sent = true,
            .secondary_stat_changed_point = std::nullopt,
            .battle_recovery_info = std::nullopt}));
    return;
  }
  client.OnEnterOpenGateRequest(owner_id,
                                game::field::FieldPoint{.x = x, .y = y},
                                static_cast<game::field::OpenGateSlot>(from));
}

}  // namespace lonems::server
