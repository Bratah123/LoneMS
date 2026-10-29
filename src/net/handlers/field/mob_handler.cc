#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

#include "game/field/field.h"
#include "game/field/move_path.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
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

  std::array<std::pair<int16_t, int16_t>, kMaxMobMoveList> multi_target{};
  const size_t target_count = packet.Decode1();
  for (size_t index = 0; index < target_count; ++index) {
    multi_target[index] = {static_cast<int16_t>(packet.Decode2()),
                           static_cast<int16_t>(packet.Decode2())};
  }
  std::array<int16_t, kMaxMobMoveList> rand_times{};
  const size_t rand_time_count = packet.Decode1();
  for (size_t index = 0; index < rand_time_count; ++index) {
    rand_times[index] = static_cast<int16_t>(packet.Decode2());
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
  request.multi_target = std::span(multi_target).first(target_count);
  request.rand_times = std::span(rand_times).first(rand_time_count);
  request.path = &path;
  field->OnMobMove(client, request,
                   (request.flags & kMobMoveNextAttackRequest) != 0,
                   game::field::FieldClock::now());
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

}  // namespace lonems::server
