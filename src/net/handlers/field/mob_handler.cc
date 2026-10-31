#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/field/move_path.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/inplace_vector.h"
#include "util/log.h"

namespace lonems::server {

namespace {

// CMob::GenerateMovePath 0xAE6B20 writes both lists with a u8 count
constexpr size_t kMaxMobMoveList = 255;
// CMob::GenerateMovePath 0xAE6B20 flag bit 0 requests the next attack
constexpr uint8_t kMobMoveNextAttackRequest = 0x01;

}  // namespace

// CMob::GenerateMovePath 0xAE6B20
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMobMove) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  game::field::MobMoveRequest request;
  request.object_id = packet.Decode4();
  [[maybe_unused]] const uint8_t template_group_flag = packet.Decode1();
  request.ctrl_sn = packet.Decode2();
  request.flags = packet.Decode1();
  request.action = packet.Decode1();
  request.target_info = packet.Decode4();

  util::InplaceVector<std::pair<int16_t, int16_t>, kMaxMobMoveList> multi_target;
  const size_t target_count = packet.Decode1();
  for (size_t index = 0; index < target_count && !packet.failed(); ++index) {
    const auto x = static_cast<int16_t>(packet.Decode2());
    const auto y = static_cast<int16_t>(packet.Decode2());
    if (!packet.failed()) {
      multi_target.emplace_back(x, y);
    }
  }
  util::InplaceVector<int16_t, kMaxMobMoveList> rand_times;
  const size_t rand_time_count = packet.Decode1();
  for (size_t index = 0; index < rand_time_count && !packet.failed(); ++index) {
    const auto rand_time = static_cast<int16_t>(packet.Decode2());
    if (!packet.failed()) {
      rand_times.push_back(rand_time);
    }
  }
  [[maybe_unused]] const uint8_t mask = packet.Decode1();
  [[maybe_unused]] const uint32_t hacked_code = packet.Decode4();
  [[maybe_unused]] const uint32_t one_time_action_cs = packet.Decode4();
  [[maybe_unused]] const uint32_t move_action_cs = packet.Decode4();
  [[maybe_unused]] const uint32_t hit_expire = packet.Decode4();
  [[maybe_unused]] const uint8_t unknown_before_path = packet.Decode1();

  game::field::MovePath path;
  path.Decode(packet, true);
  if (packet.failed()) {
    return;
  }
  request.multi_target = multi_target;
  request.rand_times = rand_times;
  request.path = &path;
  const game::field::FieldClock::time_point now =
      game::field::FieldClock::now();
  field->OnMobMove(client, request,
                   (request.flags & kMobMoveNextAttackRequest) != 0, now);
  server.field_manager().RunPendingWarps(now);
}

// CMob::ApplyControl 0xAB69E0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMobApplyCtrl) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t mob_id = packet.Decode4();
  const auto priority = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  const game::field::MobApplyControlResult result = field->OnMobApplyControl(
      client, mob_id, priority, game::field::FieldClock::now());
  if (result == game::field::MobApplyControlResult::kNotApplicable) {
    util::LogDebug("[Field {}] {} asked to control mob {}, which never asks",
                   field->field_id(), client.character_id(), mob_id);
  }
}

// sub_AB6790 0xAB6790: CMob's up-down animation ended, no server state to clear
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMobLiftingEnd) {}

// CMob::TryFirstSelfDestruction 0xAB6B70: any user the mob's attack touched
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMobSelfDestruct) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t mob_id = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    return;
  }
  if (!field->OnMobSelfDestruct(client, mob_id,
                                game::field::FieldClock::now())) {
    util::LogDebug("[Field {}] {} self destruction of mob {} refused",
                   field->field_id(), client.character_id(), mob_id);
  }
}

// sub_AB7CB0 from CMob::Update 0xAEE9E0, once an afterDead attack played
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMobAfterDeadRequest) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t mob_id = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    return;
  }
  const game::field::FieldClock::time_point now =
      game::field::FieldClock::now();
  if (!field->OnMobAfterDead(client, mob_id, now)) {
    util::LogDebug("[Field {}] {} after dead request for mob {} refused",
                   field->field_id(), client.character_id(), mob_id);
  }
  server.field_manager().RunPendingWarps(now);
}

}  // namespace lonems::server
