#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/combat/combat.h"
#include "game/combat/damage_replay.h"
#include "game/field/field.h"
#include "game/field/move_path.h"
#include "game/field/pool/summoned_pool.h"
#include "game/summoned/summoned.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/combat/user_combat.h"
#include "user/companion/user_summoned.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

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
  request.DecodeSummonedId(packet);
  const game::summoned::Summoned* attacker =
      field->summoned_pool().Find(request.summoned_id);
  if (!request.DecodeBody(packet,
                          attacker != nullptr ? attacker->skill_id() : 0)) {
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
  int32_t relay_damage = hit.damage;
  if (hit.attack_index != game::summoned::kSummonedHitNoMob) {
    game::combat::HitRequest mob_hit;
    mob_hit.attack_index = hit.attack_index;
    mob_hit.damage = hit.damage;
    mob_hit.template_id = hit.mob_template_id;
    mob_hit.mob_id = hit.has_mob_id ? hit.mob_id : 0;
    relay_damage =
        client.combat()
            .ReplaySummonedHit(mob_hit, std::chrono::steady_clock::now())
            .RelayDamage(hit.damage);
  }
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  if (const std::optional<game::field::SummonedDecoyHit> decoy =
          field->summoned_pool().OnHit(*field, client, hit, relay_damage)) {
    client.summoned().OnSummonedDecoyHit(*decoy);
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
  static_cast<void>(client.summoned().RemoveSummoned(
      summoned->skill_id(), game::summoned::SummonedLeaveType::kDefault));
}

// CSummoned::OnAssistAttackRequest 0xD5FC4B answers every LP 759 with it
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kSummonedAssistAttackDone) {
  const game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const game::field::ObjectId id = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    LogMalformed(server, client, "summon assist attack done");
    return;
  }
  const game::summoned::Summoned* summoned = field->summoned_pool().Find(id);
  if (summoned == nullptr || summoned->owner_id() != client.character_id()) {
    util::LogDebug("[{}] {} ends the assist of summon {}, which is not its own",
                   server.name(), client.character_id(), id);
    return;
  }
  client.summoned().OnSummonedAssistAttackDone(*summoned);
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
