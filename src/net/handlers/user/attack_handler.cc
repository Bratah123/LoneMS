#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <utility>

#include "game/combat/combat.h"
#include "game/combat/damage_replay.h"
#include "game/combat/grenade.h"
#include "game/companion/companion.h"
#include "game/constants/companion/companion_constants.h"
#include "game/constants/skill/combat_constants.h"
#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/skill/zero/zero_book.h"
#include "game/stat/basic_stat.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/user/user_remote_packet.h"
#include "server/channel/channel_server.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_force_atom.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_companion.h"
#include "user/companion/user_summoned.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

// CUserLocal::Update 0x15267B0 calls CheckAndSendLaserRotateInfo for these
constexpr std::array kLaserSkills = {
    game::skill::SkillId::kLuminousJrSpectralLight,
    game::skill::SkillId::kLuminous3SpectralLight,
    game::skill::SkillId::kUnknownCommonSkill1389,
    game::skill::SkillId::kUnknownCommonSkill1390,
    game::skill::SkillId::kUnknownCommonSkill1391,
    game::skill::SkillId::kUnknownCommonSkill1392,
};

[[nodiscard]] int32_t FindTeleportMasteryAttackSkill(const user::User& user) {
  for (const int32_t skill_id : game::skill::GetTeleportMasteryLookupOrder()) {
    if (user.skills().GetLearnedSkill(skill_id).learned()) {
      return skill_id;
    }
  }
  return 0;
}

// Only LP 499 gives the client a dragon, and the server keeps its companion
game::combat::AttackDecodeResult CheckDragonOrigin(
    const user::User& user, game::combat::AttackRequest& request) {
  if (!request.dragon_origin) {
    return game::combat::AttackDecodeResult::kDecoded;
  }
  if (!user.companion().placed()) {
    return game::combat::AttackDecodeResult::kMalformed;
  }
  const user::FieldPosition& owner = user.position();
  if (std::abs(request.dragon_origin->x - owner.x) >
          game::constants::kCompanionMaxOwnerDistanceX ||
      std::abs(request.dragon_origin->y - owner.y) >
          game::constants::kCompanionMaxOwnerDistanceY) {
    util::LogDebug(
        "[Channel] {} attack dragon point ({}, {}) dropped: its owner is at "
        "({}, {})",
        user.character_id(), request.dragon_origin->x, request.dragon_origin->y,
        owner.x, owner.y);
    request.dragon_origin.reset();
  }
  return game::combat::AttackDecodeResult::kDecoded;
}

void HandleAttack(user::User& user, net::InPacket& packet,
                  const game::combat::AttackType type) {
  game::combat::AttackRequest request;
  game::combat::AttackDecodeResult decoded = request.Decode(packet, type);
  // The client drew for every target it listed, whatever the server makes of it
  const game::combat::AttackDraws draws =
      user.combat().mutable_damage_replay().Draw(request);
  if (decoded == game::combat::AttackDecodeResult::kDecoded) {
    decoded = CheckDragonOrigin(user, request);
  }
  if (decoded != game::combat::AttackDecodeResult::kDecoded) {
    util::LogWarn("[Channel] {} attack (type {}, skill {}) not decoded: {}",
                  user.character_id(), std::to_underlying(type),
                  request.skill_id,
                  game::combat::AttackDecodeResultName(decoded));
    return;
  }
  if (user.field() == nullptr) {
    return;
  }
  user.combat().OnAttack(request, draws, std::chrono::steady_clock::now());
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

// CUserLocal::TryDoingSmoothingMovingShootAttackPrepare 0x14C7A10
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserMovingShootAttackPrepare) {
  game::combat::MovingShootAttackPrepareRequest request;
  if (!request.Decode(packet)) {
    util::LogWarn("[Channel] {} moving shoot prepare malformed",
                  client.character_id());
    return;
  }
  client.combat().OnMovingShootAttackPrepare(request,
                                             std::chrono::steady_clock::now());
}

// CUserLocal::TryDoingMagicAttack
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserMagicAttack) {
  HandleAttack(client, packet, game::combat::AttackType::kMagic);
}

// CUserLocal::TryDoingNonTargetForceAtomAttack 0x15178D0, one per orb tick
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserNonTargetForceAtomAttack) {
  game::combat::AttackRequest request;
  const game::combat::AttackDecodeResult decoded =
      request.DecodeNonTargetForceAtom(packet);
  const game::combat::AttackDraws draws =
      client.combat().mutable_damage_replay().Draw(request);
  if (decoded != game::combat::AttackDecodeResult::kDecoded) {
    util::LogWarn(
        "[Channel] {} non-target atom attack (skill {}) not decoded: {}",
        client.character_id(), request.skill_id,
        game::combat::AttackDecodeResultName(decoded));
    return;
  }
  // 0x15178D0 keeps only mobs still in the pool, so a tick can carry none
  if (client.field() == nullptr || request.target_count == 0) {
    return;
  }
  client.combat().OnAttack(request, draws, std::chrono::steady_clock::now());
}

// CUserLocal::DoActiveSkill_FlameOrb 0x153A1A0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserFlameOrbRequest) {
  game::combat::FlameOrbRequest request;
  if (!request.Decode(packet)) {
    util::LogWarn("[Channel] {} flame orb request malformed",
                  client.character_id());
    return;
  }
  client.force_atom().OnFlameOrbRequest(request,
                                        std::chrono::steady_clock::now());
}

// CUserLocal::TryDoingBodyAttack 0x151B580, sent by UpdateAboutBodyAttack
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserBodyAttack) {
  game::combat::AttackRequest request;
  const game::combat::AttackDecodeResult decoded =
      request.Decode(packet, game::combat::AttackType::kBody);
  const game::combat::AttackDraws draws =
      client.combat().mutable_damage_replay().Draw(request);
  if (decoded != game::combat::AttackDecodeResult::kDecoded) {
    util::LogWarn("[Channel] {} body attack (skill {}) not decoded: {}",
                  client.character_id(), request.skill_id,
                  game::combat::AttackDecodeResultName(decoded));
    return;
  }
  if (client.field() == nullptr) {
    return;
  }
  if (!game::combat::IsBodyAttackSkill(request.skill_id) ||
      !game::combat::CanBodyAttack(
          request.skill_id, client.buffs().temporary_stats(),
          client.summoned().FindSummoned(request.skill_id) != nullptr)) {
    util::LogWarn("[Channel] {} body attack with skill {} refused: not on",
                  client.character_id(), request.skill_id);
    return;
  }
  if (game::skill::IsTeleportMasterySkill(request.skill_id) &&
      request.skill_id != FindTeleportMasteryAttackSkill(client)) {
    util::LogWarn(
        "[Channel] {} body attack with skill {} refused: not the first "
        "learned Teleport Mastery",
        client.character_id(), request.skill_id);
    return;
  }
  client.combat().OnAttack(request, draws, std::chrono::steady_clock::now());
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
  client.skills().OnSkillPrepareRequest(request,
                                        std::chrono::steady_clock::now());
}

// CUserLocal::SendSkillCancelRequest 0x1536B00
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSkillCancelRequest) {
  const auto skill_id = static_cast<int32_t>(packet.Decode4());
  [[maybe_unused]] const uint8_t unknown_after_skill = packet.Decode1();
  if (packet.failed()) {
    return;
  }
  client.skills().OnSkillCancelRequest(skill_id);
}

// CUserLocal::KeyDownAreaMovePathFlush 0x149C980
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserKeyDownAreaMoving) {
  using net::packets::user_remote::KeyDownAreaMove;
  const uint8_t count = packet.Decode1();
  if (count == 0 ||
      count > net::packets::user_remote::kKeyDownAreaMoveBatchSize) {
    return;
  }
  const auto moves = packet.DecodeBuffer(count);
  if (packet.failed() || packet.remaining() != 0 ||
      std::ranges::any_of(moves, [](const uint8_t move) {
        return move > std::to_underlying(KeyDownAreaMove::kLeft);
      })) {
    return;
  }
  const auto now = std::chrono::steady_clock::now();
  const auto& hold = client.skills().keydown_hold();
  game::field::Field* field = client.field();
  if (field == nullptr || client.dead() || !hold || hold->released ||
      now - hold->last_request > game::constants::kKeydownHoldTimeout ||
      hold->skill_id != game::skill::SkillIdValue(
                            game::skill::SkillId::kLuminous2PressureVoid) ||
      !client.skills().TakeKeydownSteering(now, count)) {
    return;
  }
  field->user_pool().BroadcastCoalesced(
      net::packets::user_remote::UserKeyDownAreaMove(client.character_id(),
                                                     moves),
      &client);
}

// CUserLocal::CheckAndSendLaserRotateInfo 0x1498330
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserLaserInfoForRemote) {
  using net::packets::user_remote::LaserRotate;
  const uint32_t rotate = packet.Decode4();
  const uint32_t skill_level = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0 ||
      rotate > std::to_underlying(LaserRotate::kDown)) {
    return;
  }
  const auto now = std::chrono::steady_clock::now();
  const auto& hold = client.skills().keydown_hold();
  game::field::Field* field = client.field();
  if (field == nullptr || client.dead() || !hold || hold->released ||
      now - hold->last_request > game::constants::kKeydownHoldTimeout ||
      !std::ranges::contains(
          kLaserSkills, static_cast<game::skill::SkillId>(hold->skill_id))) {
    return;
  }
  const auto learned = client.skills().GetLearnedSkill(hold->skill_id);
  if (!learned.learned() || !std::cmp_equal(skill_level, learned.level) ||
      !client.skills().TakeKeydownSteering(now, 1)) {
    return;
  }
  field->user_pool().BroadcastCoalesced(
      net::packets::user_remote::UserLaserInfoForRemote(
          client.character_id(), static_cast<LaserRotate>(rotate),
          static_cast<uint32_t>(learned.level)),
      &client);
}

// CUser::SendFinalAttackRequestPacket 0x141A7F0, Air Riot's tail at 0x141A9C8
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserFinalAttackRequest) {
  constexpr size_t kCooltimeFormBytes = 16;
  const bool cooltime_sized = packet.remaining() == kCooltimeFormBytes;
  const auto first = static_cast<int32_t>(packet.Decode4());
  game::skill::FinalAttackRequest request;
  // get_final_attack_during_cooltime_skill: the cooltime skill comes first
  if (cooltime_sized && game::skill::GetCooltimeFinalAttack(first) != 0) {
    request.cooltime_skill_id = first;
    request.skill_id = static_cast<int32_t>(packet.Decode4());
  } else {
    request.skill_id = first;
  }
  request.delay = static_cast<int32_t>(packet.Decode4());
  request.target = packet.Decode4();
  if (game::skill::HasFinalAttackPoint(request.skill_id)) {
    request.point.left = packet.Decode1() != 0;
    request.point.x = static_cast<int16_t>(packet.Decode2());
    request.point.y = static_cast<int16_t>(packet.Decode2());
    request.zero_sub = packet.Decode1();
  }
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[Channel] {} final attack request for skill {} refused: {}",
                  client.character_id(), request.skill_id,
                  packet.failed() ? "truncated" : "trailing bytes");
    return;
  }
  client.combat().OnFinalAttackRequest(request,
                                       std::chrono::steady_clock::now());
}

// CUser::SendSkillPrepareEnd 0x1418CF0, empty
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSkillPrepareEnd) {
  client.skills().OnSkillPrepareEnd();
}

// CUserLocal::TryDoingAreaDot 0x15420C0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserAreaDotAttack) {
  game::combat::AttackRequest request;
  const game::combat::AttackDecodeResult decoded =
      request.DecodeAreaDot(packet);
  const game::combat::AttackDraws draws =
      client.combat().mutable_damage_replay().Draw(request);
  if (decoded != game::combat::AttackDecodeResult::kDecoded) {
    util::LogWarn("[Channel] {} area attack (skill {}) not decoded: {}",
                  client.character_id(), request.skill_id,
                  game::combat::AttackDecodeResultName(decoded));
    return;
  }
  if (client.field() == nullptr) {
    return;
  }
  client.combat().OnAttack(request, draws, std::chrono::steady_clock::now());
}

// CUserLocal::ThrowGrenade 0x14CC4E0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserThrowGrenade) {
  game::combat::ThrowGrenadeRequest request;
  if (!request.Decode(packet)) {
    util::LogWarn("[Channel] {} grenade throw malformed",
                  client.character_id());
    return;
  }
  client.combat().OnThrowGrenade(request, std::chrono::steady_clock::now());
}

// CGrenade::OnLimitTime 0x8D9B00
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserDestroyGrenade) {
  game::combat::DestroyGrenadeRequest request;
  if (!request.Decode(packet)) {
    util::LogWarn("[Channel] {} grenade end malformed", client.character_id());
    return;
  }
  client.combat().OnDestroyGrenade(request);
}

// CGrenade::Update 0x8DA3C0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserCreateAuraByGrenade) {
  if (client.field() == nullptr) {
    return;
  }
  game::combat::CreateAuraByGrenadeRequest request;
  if (!request.Decode(packet)) {
    util::LogWarn("[Channel] {} grenade aura malformed", client.character_id());
    return;
  }
  game::skill::OnUserCreateAuraByGrenade(client, request,
                                         std::chrono::steady_clock::now());
}

// CGrenade::SetMove 0x8D99E0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSetMoveGrenade) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  game::combat::SetMoveGrenadeRequest request;
  if (!request.Decode(packet)) {
    util::LogWarn("[Channel] {} grenade move malformed", client.character_id());
    return;
  }
  if (!game::skill::OnUserSetMoveGrenade(client, request,
                                         std::chrono::steady_clock::now())) {
    return;
  }
  field->user_pool().Broadcast(net::packets::user_remote::UserSetMoveGrenade(
                                   client.character_id(), request),
                               &client);
}

}  // namespace lonems::server
