#include "game/constants/boss/giant_boss_constants.h"
#include "game/field/encounter/gollux/gollux.h"
#include "game/field/field.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/user.h"

namespace lonems::server {

namespace {

game::field::GiantBossEncounter* GiantBossAfterBody(
    const user::User& user, const net::InPacket& packet) {
  return packet.failed() || packet.remaining() != 0
             ? nullptr
             : game::field::GiantBossEncounter::From(user);
}

}  // namespace

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGolluxFieldEnter) {
  if (auto* encounter = GiantBossAfterBody(client, packet)) {
    encounter->BeginViewer(client);
  }
}

LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kGolluxFieldEnterComplete) {
  if (auto* encounter = GiantBossAfterBody(client, packet)) {
    encounter->SyncViewer(client, game::field::FieldClock::now());
  }
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGolluxTimerExpired) {
  if (auto* encounter = GiantBossAfterBody(client, packet)) {
    encounter->TimerExpired(client, game::field::FieldClock::now());
  }
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGolluxOutRequest) {
  if (GiantBossAfterBody(client, packet) != nullptr &&
      !HasOpenConversation(server, client)) {
    RunNamedNpcScript(server, client, "gollux_exit",
                      game::constants::kGiantBossExitNpc);
  }
}

}  // namespace lonems::server
