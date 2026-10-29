#include <chrono>
#include <cstdint>

#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/skill/skill.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

void HandleAttack(user::User& user, net::InPacket& packet,
                  const game::combat::AttackType type) {
  game::combat::AttackRequest request;
  const game::combat::AttackDecodeResult decoded = request.Decode(packet, type);
  // The client drew for every target it listed, whatever the server makes of it
  const game::combat::AttackDraws draws =
      user.mutable_damage_replay().Draw(request);
  if (decoded != game::combat::AttackDecodeResult::kDecoded) {
    util::LogWarn("[Channel] {} attack (type {}, skill {}) not decoded: {}",
                  user.character_id(), static_cast<int>(type), request.skill_id,
                  game::combat::AttackDecodeResultName(decoded));
    return;
  }
  if (user.field() == nullptr) {
    return;
  }
  user.OnAttack(request, draws, std::chrono::steady_clock::now());
}

}  // namespace

// CUserLocal::TryDoingMeleeAttack
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserMeleeAttack) {
  HandleAttack(client, packet, game::combat::AttackType::kMelee);
}

// CUserLocal::TryDoingShootAttack
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserShootAttack) {
  HandleAttack(client, packet, game::combat::AttackType::kShoot);
}

// CUserLocal::TryDoingMagicAttack
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserMagicAttack) {
  HandleAttack(client, packet, game::combat::AttackType::kMagic);
}

// CUserLocal::SetDamaged 0x150A9F0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserHit) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  game::combat::HitRequest hit;
  if (!hit.Decode(packet)) {
    util::LogWarn("[Channel] {} hit not decoded", client.character_id());
    return;
  }
  const game::field::FieldClock::time_point now =
      game::field::FieldClock::now();
  field->OnUserHitByMob(client, hit, now);
  server.field_manager().RunPendingWarps(now);
}

// CUserLocal::DoActiveSkill_Prepare 0x153C6E0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSkillPrepareRequest) {
  game::combat::SkillPrepareRequest request;
  if (!request.Decode(packet)) {
    return;
  }
  client.OnSkillPrepareRequest(request, std::chrono::steady_clock::now());
}

// CUserLocal::SendSkillCancelRequest 0x1536B00
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSkillCancelRequest) {
  const auto skill_id = static_cast<int32_t>(packet.Decode4());
  [[maybe_unused]] const uint8_t unknown_after_skill = packet.Decode1();
  if (packet.failed()) {
    return;
  }
  client.OnSkillCancelRequest(skill_id);
}

// CUser::SendFinalAttackRequestPacket 0x141A7F0: skill, delay, target
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserFinalAttackRequest) {
  const game::skill::FinalAttackRequest request{
      .skill_id = static_cast<int32_t>(packet.Decode4()),
      .delay = static_cast<int32_t>(packet.Decode4()),
      .target = packet.Decode4()};
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn(
        "[Channel] {} final attack request for skill {} refused: {} "
        "(the Zero tail is not handled)",
        client.character_id(), request.skill_id,
        packet.failed() ? "truncated" : "trailing bytes");
    return;
  }
  client.OnFinalAttackRequest(request, std::chrono::steady_clock::now());
}

// CUser::SendSkillPrepareEnd 0x1418CF0, empty
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSkillPrepareEnd) {
  client.OnSkillPrepareEnd();
}

}  // namespace lonems::server
