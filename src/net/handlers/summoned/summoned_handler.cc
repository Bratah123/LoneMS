#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/field/field.h"
#include "game/field/move_path.h"
#include "game/field/pool/summoned_pool.h"
#include "game/summoned/summoned.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

void LogMalformed(const ChannelServer& server, const user::User& user,
                  const std::string_view request) {
  util::LogWarn("[{}] {} {} refused: malformed", server.name(),
                user.character_id(), request);
}

}  // namespace

// CVecCtrlSummoned::EndUpdateActive 0x160DCE0: summon id, then the path
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kSummonedMove) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const game::field::ObjectId id = packet.Decode4();
  const std::span<const uint8_t> raw_path = packet.unread();
  game::field::MovePath path;
  path.Decode(packet, true);
  if (packet.failed()) {
    LogMalformed(server, client, "summon move");
    return;
  }
  field->summoned_pool().OnMove(client, id, raw_path, path, field->user_pool());
}

// CSummoned::TryDoingAttack (virtualized), TryDoingJaguarSkill 0xD5E630
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kSummonedAttack) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  game::summoned::SummonedAttackRequest request;
  if (!request.Decode(packet)) {
    LogMalformed(server, client, "summon attack");
    return;
  }
  field->summoned_pool().OnAttack(*field, client, request,
                                  std::chrono::steady_clock::now());
}

// CSummoned::SetDamaged 0xD50560
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kSummonedHit) {
  game::summoned::SummonedHitRequest hit;
  if (!hit.Decode(packet)) {
    LogMalformed(server, client, "summon hit");
    return;
  }
  // PDamageForMvS 0xD12670 drew one +0x104 random for a mob hit that landed
  if (hit.attack_index != game::summoned::kSummonedHitNoMob && hit.damage > 0) {
    client.mutable_mob_hit_replay().DrawUnseenMobDamage();
  }
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  if (const std::optional<game::field::SummonedDecoyHit> decoy =
          field->summoned_pool().OnHit(*field, client, hit)) {
    client.OnSummonedDecoyHit(*decoy);
  }
}

// CSummoned::TryDoingHeal 0xD5CE60, TryDoingGiveBuff 0xD5D050
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kSummonedSkill) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  game::summoned::SummonedSkillRequest request;
  if (!request.Decode(packet)) {
    LogMalformed(server, client, "summon skill");
    return;
  }
  field->summoned_pool().OnSkill(*field, client, request,
                                 std::chrono::steady_clock::now());
}

// CSummoned::SendRemove 0xD48B60: the client keeps the summon until LP 748
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kRemove) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const game::field::ObjectId id = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    LogMalformed(server, client, "summon remove");
    return;
  }
  const game::summoned::Summoned* summoned = field->summoned_pool().Find(id);
  if (summoned == nullptr || summoned->owner_id() != client.character_id()) {
    util::LogDebug("[{}] {} removes summon {}, which is not its own",
                   server.name(), client.character_id(), id);
    return;
  }
  static_cast<void>(client.RemoveSummoned(
      summoned->skill_id(), game::summoned::SummonedLeaveType::kDefault));
}

// CSummoned::SendAction 0xD48580
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kSummonedAction) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  game::summoned::SummonedActionRequest request;
  if (!request.Decode(packet)) {
    LogMalformed(server, client, "summon action");
    return;
  }
  field->summoned_pool().OnAction(client, request, field->user_pool());
}

}  // namespace lonems::server
