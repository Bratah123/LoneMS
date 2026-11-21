#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

#include "game/field/field.h"
#include "game/field/field_config.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"
#include "world/party/party.h"

namespace lonems::server {

namespace {

constexpr size_t kObtacleAtomCollisionEntryBytes = 16;
constexpr size_t kMaxFallingCatcherPeers = world::party::kMaxPartyMembers - 1;

// A report only an encounter answers, sent where none runs or takes it
void LogNoEncounter(const ChannelServer& server, const user::User& user,
                    const net::opcode::Client opcode,
                    const net::InPacket& packet) {
  net::LogUnhandledPacket(server.name(), user.socket(),
                          std::to_underlying(opcode), packet);
}

}  // namespace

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

// CFallingCatcher::IsUserCollision 0x736F50: the catcher's key
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserCatchDebuffCollision) {
  const uint32_t key = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    return;
  }
  game::field::Field* field = client.field();
  if (field == nullptr || !field->OnCatchDebuffCollision(
                              client, key, game::field::FieldClock::now())) {
    LogNoEncounter(server, client,
                   net::opcode::Client::kUserCatchDebuffCollision, packet);
  }
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserDazzleHit) {
  const auto template_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    return;
  }
  game::field::Field* field = client.field();
  if (field == nullptr ||
      !field->OnUserDazzleHit(client, template_id,
                              game::field::FieldClock::now())) {
    LogNoEncounter(server, client, net::opcode::Client::kUserDazzleHit, packet);
  }
}

// The client's own report of who a catcher struck. Nothing acts on it
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFallingCatcherHackCheck) {
  const game::field::Field* field = client.field();
  if (field == nullptr || field->instance() == nullptr ||
      field->instance()->running_encounter() == nullptr) {
    LogNoEncounter(server, client,
                   net::opcode::Client::kFallingCatcherHackCheck, packet);
    return;
  }
  std::array<uint32_t, kMaxFallingCatcherPeers> peers{};
  [[maybe_unused]] const uint8_t hit = packet.Decode1();
  const uint32_t count = packet.Decode4();
  bool valid = !packet.failed() && count <= peers.size() &&
               packet.remaining() == count * sizeof(uint32_t);
  for (size_t index = 0; valid && index < count; ++index) {
    const uint32_t id = packet.Decode4();
    valid = id != client.character_id() &&
            field->user_pool().Find(id) != nullptr &&
            !std::ranges::contains(std::span(peers).first(index), id);
    peers[index] = id;
  }
  if (!valid) {
    util::LogDebug("[Field {}] invalid falling catcher report from {}",
                   field->field_id(), client.character_id());
  }
}

// The controller reports before CP 641. Each struck player reports via CP 111
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMobAreaAttackDisease) {
  const uint32_t mob_id = packet.Decode4();
  const auto slot = static_cast<int32_t>(packet.Decode4());
  const auto x = static_cast<int32_t>(packet.Decode4());
  const auto y = static_cast<int32_t>(packet.Decode4());
  const auto delay_ms = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    return;
  }
  const game::field::Field* field = client.field();
  if (field == nullptr ||
      !field->OnMobAreaAttackDisease(client, mob_id, slot, x, y, delay_ms)) {
    LogNoEncounter(server, client, net::opcode::Client::kMobAreaAttackDisease,
                   packet);
  }
}

}  // namespace lonems::server
