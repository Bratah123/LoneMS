#include <cstdint>

#include "game/field/field.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"

namespace lonems::server {
namespace {

// CUIFadeYesNo 0x7365BC writes 1 for yes, 0x735E0E and 0x14CE576 write 0
enum class MultiRideInviteAnswer : uint32_t { kDeclined, kAccepted };

}  // namespace

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMultiRideInviteResult) {
  const uint32_t driver_id = packet.Decode4();
  const auto answer = static_cast<MultiRideInviteAnswer>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0 || client.field() == nullptr ||
      (answer != MultiRideInviteAnswer::kDeclined &&
       answer != MultiRideInviteAnswer::kAccepted)) {
    return;
  }
  client.field()->OnMultiRideInviteResult(
      client, driver_id, answer == MultiRideInviteAnswer::kAccepted,
      game::field::FieldClock::now());
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMultiRideGetOffRequest) {
  if (packet.remaining() == 0 && client.field() != nullptr &&
      client.multi_ride().passenger() != nullptr) {
    client.field()->ReleaseMultiRide(client);
  }
}

}  // namespace lonems::server
