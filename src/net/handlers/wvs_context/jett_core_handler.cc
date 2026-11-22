#include <cstdint>
#include <utility>

#include "game/character/core_aura/core_aura.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/bohab_manager_packet.h"
#include "server/channel/channel_server.h"
#include "user/stat/user_inner_ability.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

// Every sender writes one u32 Use slot, so anything else is answered with 0
void OnJettCoreRequest(user::User& client, net::InPacket& packet,
                       const game::character::JettCoreRequest kind) {
  const uint32_t slot = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[Item] {} Core Aura request {} malformed",
                  client.character_id(), std::to_underlying(kind));
    client.socket().SendPacket(
        net::packets::wvs_context::BohabManagerCharacterDataFailed());
    return;
  }
  client.inner_ability().OnJettCoreRequest(kind, slot);
}

}  // namespace

// SendJettCoreReconfigureRequest 0x16BC340, answered by LP 351
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kJettCoreReconfigureRequest) {
  OnJettCoreRequest(client, packet,
                    game::character::JettCoreRequest::kReconfigure);
}

// SendJettCoreSolidifyRequest 0x16BC5E0, answered by LP 351
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kJettCoreSolidifyRequest) {
  OnJettCoreRequest(client, packet,
                    game::character::JettCoreRequest::kSolidify);
}

// SendJettCoreRotateRequest 0x16BC9A0, answered by LP 351
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kJettCoreRotateRequest) {
  OnJettCoreRequest(client, packet, game::character::JettCoreRequest::kRotate);
}

}  // namespace lonems::server
