#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/field/move_path.h"
#include "game/field/pool/mob_pool.h"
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
// CMob::DamageShareInfoUpdate 0xAB7E20 sends MsInterSectRect != 0, so 0 or 1
constexpr uint8_t kMobDamageShareInside = 1;
constexpr uint8_t kMobSkillDelayEndOfDelay = 0;
constexpr uint8_t kMobSkillDelayEndOfSequenceStep = 1;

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

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMobCreateFireWalk) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t mob_id = packet.Decode4();
  const auto skill = static_cast<int32_t>(packet.Decode4());
  const auto level = static_cast<int32_t>(packet.Decode4());
  const auto x = static_cast<int16_t>(packet.Decode2());
  const auto y = static_cast<int16_t>(packet.Decode2());
  if (packet.failed() || packet.remaining() != 0) {
    return;
  }
  field->OnMobCreateFireWalk(client, mob_id, skill, level, x, y,
                             game::field::FieldClock::now());
}

// CMob::Update 0xAEE9E0: a mob's body met a damagedByMob mob's body
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMobHitByMob) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t attacker_id = packet.Decode4();
  const uint32_t character_id = packet.Decode4();
  const uint32_t target_id = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0 ||
      character_id != client.character_id()) {
    return;
  }
  const game::field::FieldClock::time_point now =
      game::field::FieldClock::now();
  if (!field->OnMobHitByMob(attacker_id, target_id, now)) {
    util::LogDebug("[Field {}] {} touch of mob {} on mob {} dropped",
                   field->field_id(), client.character_id(), attacker_id,
                   target_id);
  }
  server.field_manager().RunPendingWarps(now);
}

// CMob::SetDamagedByMob 0xAE1410, CMinion::DoAttackHostileMinion 0xA94860
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMobAttackMob) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  game::field::MobAttackMobRequest request;
  request.attacker = packet.Decode4();
  const uint32_t character_id = packet.Decode4();
  request.target = packet.Decode4();
  request.minion = packet.Decode1() != 0;
  request.attack = static_cast<int8_t>(packet.Decode1());
  request.damage = static_cast<int32_t>(packet.Decode4());
  request.left = packet.Decode1() != 0;
  [[maybe_unused]] const uint16_t target_center_x = packet.Decode2();
  [[maybe_unused]] const uint16_t target_center_y = packet.Decode2();
  if (packet.failed() || packet.remaining() != 0 ||
      character_id != client.character_id()) {
    return;
  }
  const game::field::FieldClock::time_point now =
      game::field::FieldClock::now();
  if (!field->OnMobAttackMob(client, request, now)) {
    util::LogDebug("[Field {}] {} attack of mob {} on mob {} dropped",
                   field->field_id(), client.character_id(), request.attacker,
                   request.target);
  }
  server.field_manager().RunPendingWarps(now);
}

// CMob::InitMobUpDownState 0xAB6790 resets the up-down state, nothing to clear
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

// CMob::TrySelfDestructionCollisionGroup 0xAB6EA0: resent every update
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kMobSelfDestructCollisionGroup) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t mob_id = packet.Decode4();
  const uint32_t other_mob_id = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    return;
  }
  static_cast<void>(field->OnMobSelfDestructCollisionGroup(
      mob_id, other_mob_id, game::field::FieldClock::now()));
}

// CMob::SendExplosionStart 0xAB7F50: u32 mob, u32 character, u32 skill
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMobExplosionStart) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t mob_id = packet.Decode4();
  const uint32_t character_id = packet.Decode4();
  const auto skill_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[Field {}] {} sent a malformed explosion start",
                  field->field_id(), client.character_id());
    return;
  }
  if (!field->OnMobExplosionStart(client, mob_id, character_id, skill_id)) {
    util::LogDebug("[Field {}] {} explosion start of mob {} skill {} dropped",
                   field->field_id(), client.character_id(), mob_id, skill_id);
  }
}

// CMob::DamageShareInfoUpdate 0xAB7E20: u32 mob, u8 body rect meets the zone
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMobDamageShareInfo) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t mob_id = packet.Decode4();
  const uint8_t inside = packet.Decode1();
  if (packet.failed() || packet.remaining() != 0 ||
      inside > kMobDamageShareInside) {
    util::LogWarn("[Field {}] {} sent a malformed damage share report",
                  field->field_id(), client.character_id());
    return;
  }
  if (!field->OnMobDamageShareInfo(client, mob_id,
                                   inside == kMobDamageShareInside,
                                   game::field::FieldClock::now())) {
    util::LogDebug("[Field {}] {} damage share report {} for mob {} refused",
                   field->field_id(), client.character_id(), inside, mob_id);
  }
}

// CMob::SendRequsetAfterDead 0xAB7CB0 from CMob::Update, after afterDead plays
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

// CMob::SendRequestEscortPath 0xAB7590, each LP 763 that gives this client
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMobRequestEscortInfo) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t mob_id = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    return;
  }
  if (!field->OnMobRequestEscortInfo(client, mob_id,
                                     game::field::FieldClock::now())) {
    util::LogDebug("[Escort] Field {} {} path request for mob {} unanswered",
                   field->field_id(), client.character_id(), mob_id);
  }
}

// CMob::SendCollisionEscort 0xAB74F0 from CollisionDetectEscortDest 0x1600D00
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMobEscortCollision) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t mob_id = packet.Decode4();
  const uint32_t dest_index = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    return;
  }
  const game::field::FieldClock::time_point now =
      game::field::FieldClock::now();
  if (!field->OnMobEscortCollision(client, mob_id, dest_index, now)) {
    util::LogDebug("[Escort] Field {} {} node {} of mob {} not taken",
                   field->field_id(), client.character_id(), dest_index,
                   mob_id);
  }
  server.field_manager().RunPendingWarps(now);
}

// CMob::SendEscortStopEndRequest 0xAB7630, which no static path reaches
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMobEscortStopEndRequest) {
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
  if (!field->OnMobEscortStopEndRequest(client, mob_id, now)) {
    util::LogDebug("[Escort] Field {} {} stop end request for mob {} early",
                   field->field_id(), client.character_id(), mob_id);
  }
  server.field_manager().RunPendingWarps(now);
}

// The controller reports each area cell before the attack's CP 641
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMobAreaAttackDisease) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t mob_id = packet.Decode4();
  const uint32_t attack_index = packet.Decode4();
  const auto x = static_cast<int32_t>(packet.Decode4());
  const auto y = static_cast<int32_t>(packet.Decode4());
  const uint32_t delay_ms = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0 ||
      !std::in_range<int32_t>(attack_index) ||
      !std::in_range<int32_t>(delay_ms)) {
    return;
  }
  const game::field::MobAreaAttackReport report{
      .mob_id = mob_id,
      .attack_index = static_cast<int32_t>(attack_index),
      .x = x,
      .y = y,
      .delay_ms = static_cast<int32_t>(delay_ms)};
  if (std::as_const(*field).OnMobAreaAttackDisease(
          client, report.mob_id, report.attack_index, report.x, report.y,
          report.delay_ms)) {
    return;
  }
  field->OnMobAreaAttackDisease(client, report, game::field::FieldClock::now());
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMobSkillDelayEnd) {
  const game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t mob_id = packet.Decode4();
  const uint32_t skill = packet.Decode4();
  const uint32_t level = packet.Decode4();
  const uint8_t sequence = packet.Decode1();
  const bool sequence_step = sequence == kMobSkillDelayEndOfSequenceStep;
  const uint32_t rects_left = sequence_step ? packet.Decode4() : 0;
  if (packet.failed() || packet.remaining() != 0 ||
      (sequence != kMobSkillDelayEndOfDelay && !sequence_step)) {
    util::LogDebug("[Field {}] {} sent a malformed mob skill delay end",
                   field->field_id(), client.character_id());
    return;
  }
  if (field->mob_pool().Find(mob_id) == nullptr) {
    util::LogDebug("[Field {}] {} delay end of mob {} not in the field",
                   field->field_id(), client.character_id(), mob_id);
    return;
  }
  util::LogDebug(
      "[Field {}] {} delay end of mob {} skill {}/{} sequence {} rects left "
      "{} dropped",
      field->field_id(), client.character_id(), mob_id, skill, level, sequence,
      rects_left);
}

}  // namespace lonems::server
