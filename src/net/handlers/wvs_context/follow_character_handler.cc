#include <cstdint>
#include <optional>

#include "game/field/field.h"
#include "net/packet_handler.h"
#include "net/packets/user/follow_character_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"

namespace lonems::server {
namespace {

// SendFollowCharacterRequest 0x1700318 writes the automatic retry flag
enum class FollowRequestType : uint8_t { kInitial, kAutomatic };
// SendFollowCharacterRequest 0x1700326 writes the cancel flag
enum class FollowRequestAction : uint8_t { kRequest, kCancel };
// OnSetPassenserRequest 0x16E18B8 and 0x16E195F write the decision
enum class PassenserResult : uint8_t { kRejected, kAccepted };
// SendFollowCharacterWithdraw 0x16DAFB7 writes the single withdrawal byte
constexpr uint8_t kFollowCharacterWithdraw = 0;

}  // namespace

LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserFollowCharacterRequest) {
  using game::field::Field;
  using game::field::FieldClock;
  using game::field::FollowCharacterFailure;
  using game::field::FollowPhase;
  using game::field::kNoFollowCharacter;
  const uint32_t driver_id = packet.Decode4();
  const auto type = static_cast<FollowRequestType>(packet.Decode1());
  const auto action = static_cast<FollowRequestAction>(packet.Decode1());
  Field* field = client.field();
  if (packet.failed() || packet.remaining() != 0 || field == nullptr) {
    return;
  }
  if (driver_id == kNoFollowCharacter && type == FollowRequestType::kInitial &&
      action == FollowRequestAction::kCancel) {
    const bool reset_by_stop =
        client.follow().phase == FollowPhase::kRequesting;
    field->StopFollowing(client);
    if (!reset_by_stop) {
      client.socket().SendPacket(net::packets::user::UserFollowCharacterFailed(
          FollowCharacterFailure::kReset, kNoFollowCharacter));
    }
  } else if (driver_id != kNoFollowCharacter &&
             action == FollowRequestAction::kRequest &&
             (type == FollowRequestType::kInitial ||
              type == FollowRequestType::kAutomatic)) {
    field->RequestFollowCharacter(client, driver_id, FieldClock::now());
  }
}

LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserFollowCharacterWithdraw) {
  const uint8_t reserved = packet.Decode1();
  if (!packet.failed() && packet.remaining() == 0 &&
      reserved == kFollowCharacterWithdraw && client.field() != nullptr) {
    client.field()->StopFollowing(client);
  }
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kSetPassenserResult) {
  using game::field::FollowCharacterFailure;
  const uint32_t passenger_id = packet.Decode4();
  const auto result = static_cast<PassenserResult>(packet.Decode1());
  std::optional<FollowCharacterFailure> failure;
  if (result == PassenserResult::kRejected) {
    failure = static_cast<FollowCharacterFailure>(packet.Decode4());
    if (*failure != FollowCharacterFailure::kUnavailableHere &&
        *failure != FollowCharacterFailure::kDeclined) {
      return;
    }
  } else if (result != PassenserResult::kAccepted) {
    return;
  }
  if (!packet.failed() && packet.remaining() == 0 &&
      client.field() != nullptr) {
    client.field()->OnSetPassenserResult(client, passenger_id, failure,
                                         game::field::FieldClock::now());
  }
}

}  // namespace lonems::server
