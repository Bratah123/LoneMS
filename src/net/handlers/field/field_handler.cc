#include <cstddef>
#include <cstdint>

#include "game/field/field.h"
#include "game/field/field_config.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"

namespace lonems::server {

namespace {

constexpr size_t kObtacleAtomCollisionEntryBytes = 16;

}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFishingInfo) {}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kObtacleAtomCollision) {
  const uint32_t count = packet.Decode4();
  if (packet.failed() || count > game::field::kMaxObtacleAtomCollisions ||
      packet.remaining() != size_t{count} * kObtacleAtomCollisionEntryBytes) {
    return;
  }
  game::field::Field* field = client.field();
  for (uint32_t index = 0; index < count; ++index) {
    const uint32_t key = packet.Decode4();
    [[maybe_unused]] const uint32_t hit_type = packet.Decode4();
    [[maybe_unused]] const uint32_t user_x = packet.Decode4();
    [[maybe_unused]] const uint32_t user_y = packet.Decode4();
    if (packet.failed()) {
      return;
    }
    if (field != nullptr) {
      field->OnObtacleAtomEnded(client.character_id(), key);
    }
  }
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserDebuffObjCollision) {
  const uint32_t key = packet.Decode4();
  const uint32_t data_type = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    return;
  }
  if (game::field::Field* field = client.field()) {
    field->OnDebuffObjCollision(client, key, data_type,
                                game::field::FieldClock::now());
  }
}

}
