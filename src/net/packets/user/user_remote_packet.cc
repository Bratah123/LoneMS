#include "net/packets/user/user_remote_packet.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <utility>

#include "game/combat/calc_damage/attack_post_step.h"
#include "game/combat/combat.h"
#include "game/combat/grenade.h"
#include "game/constants/job/evan_constants.h"
#include "game/guild/guild_mark.h"
#include "game/skill/sengoku/kanna/kanna_combat.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::user_remote {

namespace {

// CUserRemote::OnAttack 0x1577640 first u8. Only non-targeting shoot reads it
constexpr uint8_t kUnknownRemoteAttackFlag = 0;
// CUserRemote::OnAttack 0x1577640 option bytes. 0 adds no optional block
constexpr uint8_t kRemoteAttackNoOption = 0;
constexpr uint8_t kRemoteAttackNoOption2 = 0;
// CUserRemote::OnAttack 0x1577640 reads a u8 (and a u32 when set) for these
constexpr std::array<int32_t, 3> kRemoteAttackPassiveSkills = {
    40021185, 42001006, 80011067};
constexpr uint8_t kNoRemoteAttackPassiveLevel = 0;
// CUserRemote::OnAttack 0x1577640 reads speed and targets up to this action
constexpr uint16_t kMaxRemoteAttackAction = 0x461;
// CUserRemote::OnAttack 0x1577640 u8 before each line -> ATTACKINFO +88
constexpr uint8_t kRemoteAttackNotCritical = 0;
constexpr uint8_t kRemoteAttackCritical = 1;
// The hyper level LP 532 reads. 0 adds no skill id and no extra projectiles
constexpr uint8_t kNoRemoteShootHyperLevel = 0;
// CUserRemote::OnAttack 0x1577640 reads the keydown time for these
constexpr std::array<int32_t, 4> kRemoteKeydownTimeSkills = {
    2321001, 2221052, 11121052, 12121054};
// CUserRemote::OnAttack 0x1577640 keydown rect move when none was sent
constexpr int16_t kNoRemoteRectMove = 0;
// CUserRemote::OnAttack 0x1577640 Zero byte, 1 goes to OnTagAssist 0x1584C50
constexpr uint8_t kRemoteZeroMainAttack = 0;
constexpr uint8_t kRemoteZeroTagAssist = 1;
// CUserRemote::OnAttack 0x1577640 returns right after the Zero byte for this
constexpr int32_t kRemoteZeroNoBodySkill = 101110104;
// CUserRemote::OnAttack 0x1577640 two u32 for this skill only off the tag path
constexpr int32_t kRemoteZeroShadowStrikeBlade = 101000202;
// CUserRemote::OnAttack 0x1577640 u32 after Formation Attack's targets
constexpr int32_t kRemoteFormationAttackSkill = 112110003;
constexpr uint32_t kUnknownRemoteFormationAttackValue = 0;
// CUserRemote::OnAttack 0x1577640: LP 734's delay and points after the targets
constexpr int32_t kRemoteSoulBombSkill = 42100007;

// CUserRemote::OnHit 0x1578FA0 u8 after the damage, a critical mark
constexpr uint8_t kRemoteHitNotCritical = 0;
constexpr uint32_t kRemoteHitSkillObjectIgnored = 0;
// CUserRemote::OnHit 0x1578FA0 u32 after the mob id, never read
constexpr uint32_t kUnknownRemoteHitValue = 0;
// CUserRemote::OnHit 0x1578FA0 stance flags: bit 0 reads a u32, bit 1 jaguar
constexpr uint8_t kRemoteHitStanceSkillFlag = 0x01;
// The two bits OnHit 0x1578FA0 reads from the CP 111 stance byte
constexpr uint8_t kRemoteHitStanceFlags = 0x03;
// CUserRemote::OnHit 0x1578FA0 reads a skill id after damage -1
constexpr int32_t kRemoteHitMissDamage = -1;

// CUserRemote::OnSkillPrepare 0x1569740 reads the speed below this action
constexpr uint16_t kRemotePrepareSpeedActionLimit = 0x462;

constexpr int kLeftShift = 15;
constexpr int kTargetCountShift = 4;

opcode::Server AttackOpcode(const game::combat::AttackType type) {
  switch (type) {
    case game::combat::AttackType::kShoot:
      return opcode::Server::kUserShootAttack;
    case game::combat::AttackType::kMagic:
      return opcode::Server::kUserMagicAttack;
    case game::combat::AttackType::kBody:
      return opcode::Server::kUserBodyAttack;
    case game::combat::AttackType::kMelee:
      break;
  }
  return opcode::Server::kUserMeleeAttack;
}

uint16_t ActionWord(const uint16_t action, const bool left) {
  return static_cast<uint16_t>(action | (left ? 1U << kLeftShift : 0U));
}

void EncodeRemoteTargets(OutPacket& packet,
                         const game::combat::AttackRequest& request,
                         const bool line_counts) {
  for (const game::combat::AttackTarget& target : request.target_list()) {
    packet.Encode4(target.mob_id);
    if (target.mob_id == 0) {
      continue;
    }
    packet.Encode1(target.hit_action);
    packet.Encode1(target.foreground_action != 0 ? 1 : 0);
    packet.Encode1(target.alone != 0 ? 1 : 0);
    packet.Encode2(target.delay);
    const uint8_t lines = line_counts ? target.line_count : request.hit_count;
    if (line_counts) {
      packet.Encode1(lines);
    }
    for (uint8_t hit = 0; hit < lines; ++hit) {
      if (!line_counts) {
        packet.Encode1(target.critical[hit] ? kRemoteAttackCritical
                                            : kRemoteAttackNotCritical);
      }
      packet.Encode4(static_cast<uint32_t>(target.damage[hit]));
    }
  }
}

// The point is read as a u32, so a negative coordinate is sign extended
void EncodePoint32(OutPacket& packet, const int16_t x, const int16_t y) {
  packet.Encode4(static_cast<uint32_t>(static_cast<int32_t>(x)));
  packet.Encode4(static_cast<uint32_t>(static_cast<int32_t>(y)));
}

}  // namespace

// CUserRemote::OnAttack 0x1577640 and CUserZeroSub::OnTagAssist 0x1584C50
OutPacket UserAttack(const RemoteAttacker& attacker,
                     const game::combat::AttackRequest& request) {
  OutPacket packet(AttackOpcode(request.type));
  packet.Encode4(attacker.character_id);
  packet.Encode1(kUnknownRemoteAttackFlag);
  packet.Encode1(static_cast<uint8_t>(
      (request.target_count << kTargetCountShift) | request.hit_count));
  packet.Encode1(attacker.level);
  packet.Encode1(request.skill_level);
  // The client reads no skill id, and so tests none, for level 0
  const int32_t skill_id = request.skill_level != 0 ? request.skill_id : 0;
  if (skill_id != 0) {
    packet.Encode4(static_cast<uint32_t>(skill_id));
  }
  const int16_t point_x =
      request.has_attack_point ? request.point_x : attacker.x;
  const int16_t point_y =
      request.has_attack_point ? request.point_y : attacker.y;
  const bool zero = game::combat::IsZeroSkill(skill_id);
  const bool tag_assist = zero && request.zero_tag != 0;
  if (zero) {
    packet.Encode1(tag_assist ? kRemoteZeroTagAssist : kRemoteZeroMainAttack);
    if (tag_assist) {
      packet.Encode2(static_cast<uint16_t>(
          request.has_user_position ? request.user_x : attacker.x));
      packet.Encode2(static_cast<uint16_t>(
          request.has_user_position ? request.user_y : attacker.y));
    }
  }
  if (!tag_assist && skill_id == kRemoteZeroNoBodySkill) {
    return packet;
  }
  if (request.type == game::combat::AttackType::kShoot &&
      game::combat::HasAdvancedCountHyperSkill(skill_id)) {
    packet.Encode1(kNoRemoteShootHyperLevel);
  }
  if (!tag_assist &&
      std::ranges::contains(kRemoteAttackPassiveSkills, skill_id)) {
    packet.Encode1(kNoRemoteAttackPassiveLevel);
  }
  packet.Encode1(kRemoteAttackNoOption);
  packet.Encode1(kRemoteAttackNoOption2);
  packet.Encode4(request.by_summoned_id);
  packet.Encode2(ActionWord(request.action, request.left));
  if (request.action > kMaxRemoteAttackAction) {
    return packet;
  }
  packet.Encode1(request.action_type);
  packet.Encode1(request.attack_speed);
  packet.Encode4(static_cast<uint32_t>(attacker.bullet_item_id));
  EncodeRemoteTargets(packet, request,
                      !tag_assist && game::combat::IsSoulShearSkill(skill_id));
  if (!tag_assist &&
      std::ranges::contains(kRemoteKeydownTimeSkills, skill_id)) {
    packet.Encode4(request.keydown);
  } else if (game::combat::IsRemoteAttackPointSkill(skill_id) &&
             (!tag_assist || skill_id != kRemoteZeroShadowStrikeBlade)) {
    EncodePoint32(packet, point_x, point_y);
  }
  if (game::combat::IsKeydownRectMoveSkill(skill_id)) {
    packet.Encode2(static_cast<uint16_t>(
        request.has_rect_move ? request.rect_move_x : kNoRemoteRectMove));
    packet.Encode2(static_cast<uint16_t>(
        request.has_rect_move ? request.rect_move_y : kNoRemoteRectMove));
  }
  if (tag_assist) {
    return packet;
  }
  if (skill_id == kRemoteFormationAttackSkill) {
    packet.Encode4(kUnknownRemoteFormationAttackValue);
  } else if (skill_id == kRemoteSoulBombSkill) {
    const game::skill::SoulBombTicket ticket =
        attacker.skill_values != nullptr
            ? game::skill::GetSoulBombTicket(*attacker.skill_values)
            : game::skill::SoulBombTicket{};
    packet.Encode2(static_cast<uint16_t>(ticket.delay.count()));
    packet.Encode1(static_cast<uint8_t>(ticket.count));
    for (const game::combat::AttackPoint& point : ticket.point_list()) {
      packet.Encode2(static_cast<uint16_t>(point.x));
      packet.Encode2(static_cast<uint16_t>(point.y));
    }
  }
  return packet;
}

OutPacket UserHit(const uint32_t character_id,
                  const game::combat::HitRequest& hit, const int32_t damage,
                  const int32_t stance_skill_id) {
  OutPacket packet(opcode::Server::kUserHit);
  packet.Encode4(character_id);
  packet.Encode1(static_cast<uint8_t>(hit.attack_index));
  packet.Encode4(static_cast<uint32_t>(damage));
  packet.Encode1(kRemoteHitNotCritical);
  if (hit.attack_index == game::combat::kHitBySkillObject) {
    packet.Encode4(static_cast<uint32_t>(hit.mob_skill_id));
    packet.Encode4(kRemoteHitSkillObjectIgnored);
    packet.Encode4(hit.mob_skill_param);
  }
  if (hit.by_mob()) {
    packet.Encode4(static_cast<uint32_t>(hit.template_id));
    packet.Encode1(hit.left ? 1 : 0);
    packet.Encode4(hit.mob_id);
    packet.Encode4(kUnknownRemoteHitValue);
    packet.Encode4(static_cast<uint32_t>(hit.reflect_damage));
    packet.Encode1(hit.guard);
    if (hit.reflect_damage > 0) {
      packet.Encode1(hit.guard);
      packet.Encode4(hit.mob_id);
      packet.Encode1(hit.reflect_hit_action);
      packet.Encode2(static_cast<uint16_t>(hit.reflect_x));
      packet.Encode2(static_cast<uint16_t>(hit.reflect_y));
    }
    const uint8_t stance = hit.stance & kRemoteHitStanceFlags;
    packet.Encode1(stance);
    if ((stance & kRemoteHitStanceSkillFlag) != 0) {
      packet.Encode4(static_cast<uint32_t>(stance_skill_id));
    }
  }
  packet.Encode4(static_cast<uint32_t>(damage));
  if (damage == kRemoteHitMissDamage) {
    packet.Encode4(static_cast<uint32_t>(hit.evasion_skill_id));
  }
  return packet;
}

// OnUserRemotePacket 0x155B050, OnKeyDownAreaMovePath 0x1568910
OutPacket UserKeyDownAreaMove(const uint32_t character_id,
                              const std::span<const uint8_t> moves) {
  OutPacket packet(opcode::Server::kUserKeyDownAreaMove);
  packet.Encode4(character_id);
  packet.Encode1(static_cast<uint8_t>(moves.size()));
  packet.EncodeBuffer(moves);
  return packet;
}

OutPacket UserSkillPrepare(const uint32_t character_id,
                           const game::combat::SkillPrepareRequest& request) {
  OutPacket packet(opcode::Server::kUserSkillPrepare);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(request.skill_id));
  packet.Encode1(request.skill_level);
  packet.Encode2(ActionWord(request.action, request.left));
  if (request.action < kRemotePrepareSpeedActionLimit) {
    packet.Encode1(request.attack_speed);
    if (request.has_rect_move) {
      packet.Encode2(static_cast<uint16_t>(request.rect_move_x));
      packet.Encode2(static_cast<uint16_t>(request.rect_move_y));
    }
  }
  return packet;
}

OutPacket UserMovingShootAttackPrepare(
    const uint32_t character_id, const uint8_t level, const uint8_t skill_level,
    const game::combat::MovingShootAttackPrepareRequest& request) {
  OutPacket packet(opcode::Server::kUserMovingShootAttackPrepare);
  packet.Encode4(character_id);
  packet.Encode1(level);
  packet.Encode1(skill_level);
  // The client reads no skill id, and so tests none, for level 0
  if (skill_level != 0) {
    packet.Encode4(static_cast<uint32_t>(request.skill_id));
  }
  packet.Encode2(ActionWord(request.action, request.left));
  packet.Encode1(request.attack_speed);
  return packet;
}

OutPacket UserSkillCancel(const uint32_t character_id, const int32_t skill_id) {
  OutPacket packet(opcode::Server::kUserSkillCancel);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  return packet;
}

// OnUserRemotePacket 0x155B050, OnLaserInfoForRemote 0x1567FA0
OutPacket UserLaserInfoForRemote(const uint32_t character_id,
                                 const LaserRotate rotate,
                                 const uint32_t skill_level) {
  OutPacket packet(opcode::Server::kUserLaserInfoForRemote);
  packet.Encode4(character_id);
  packet.Encode4(std::to_underlying(rotate));
  packet.Encode4(skill_level);
  return packet;
}

OutPacket UserThrowGrenade(const uint32_t character_id,
                           const game::combat::ThrowGrenadeRequest& request,
                           const int32_t level) {
  OutPacket packet(opcode::Server::kUserThrowGrenade);
  packet.Encode4(character_id);
  packet.Encode4(request.key);
  packet.Encode4(static_cast<uint32_t>(request.x));
  packet.Encode4(static_cast<uint32_t>(request.y));
  packet.Encode4(static_cast<uint32_t>(request.unknown_throw_arg));
  packet.Encode4(static_cast<uint32_t>(request.skill_id));
  packet.Encode4(request.summoned_id);
  packet.Encode4(static_cast<uint32_t>(level));
  packet.Encode1(request.left ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(request.action_speed));
  return packet;
}

OutPacket FlameWizardFlameWalkEffect(const uint32_t character_id) {
  OutPacket packet(opcode::Server::kFlameWizardFlameWalkEffect);
  packet.Encode4(character_id);
  return packet;
}

OutPacket FlameWizardFlareBlink(const uint32_t character_id,
                                const FlareBlinkChange change,
                                const int32_t level, const int16_t x,
                                const int16_t y) {
  OutPacket packet(opcode::Server::kFlameWizardFlareBlink);
  packet.Encode4(character_id);
  packet.Encode1(change == FlareBlinkChange::kClear ? 1 : 0);
  if (change == FlareBlinkChange::kClear) {
    return packet;
  }
  packet.Encode1(change == FlareBlinkChange::kTeleport ? 1 : 0);
  packet.Encode2(static_cast<uint16_t>(level));
  // 0x1663B90: set draws at the first point, teleport at the second
  packet.Encode2(static_cast<uint16_t>(x));
  packet.Encode2(static_cast<uint16_t>(y));
  packet.Encode2(static_cast<uint16_t>(x));
  packet.Encode2(static_cast<uint16_t>(y));
  return packet;
}

OutPacket UserDestroyGrenade(const uint32_t character_id, const uint32_t key) {
  OutPacket packet(opcode::Server::kUserDestroyGrenade);
  packet.Encode4(character_id);
  packet.Encode4(key);
  return packet;
}

OutPacket UserSetMoveGrenade(
    const uint32_t character_id,
    const game::combat::SetMoveGrenadeRequest& request) {
  OutPacket packet(opcode::Server::kUserSetMoveGrenade);
  packet.Encode4(character_id);
  packet.Encode4(request.key);
  packet.Encode8(std::bit_cast<uint64_t>(request.walk_speed));
  packet.Encode4(static_cast<uint32_t>(request.end_x));
  packet.Encode1(request.left ? 1 : 0);
  return packet;
}

OutPacket UserHitByCounter(const uint32_t character_id, const int32_t damage) {
  OutPacket packet(opcode::Server::kUserHitByCounter);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(damage));
  return packet;
}

OutPacket PyramidLethalAttack(const uint32_t character_id,
                              const std::span<const PyramidLethalHit> hits) {
  OutPacket packet(opcode::Server::kPyramidLethalAttack);
  packet.Encode4(character_id);
  const size_t count =
      std::min<size_t>(hits.size(), std::numeric_limits<uint8_t>::max());
  packet.Encode1(static_cast<uint8_t>(count));
  for (const PyramidLethalHit& hit : hits.first(count)) {
    packet.Encode4(hit.mob_id);
    packet.Encode4(static_cast<uint32_t>(hit.damage));
  }
  return packet;
}

OutPacket UserGuildNameChanged(const uint32_t character_id,
                               const std::string_view guild_name) {
  OutPacket packet(opcode::Server::kUserGuildNameChanged);
  packet.Encode4(character_id);
  packet.EncodeStr(guild_name);
  return packet;
}

OutPacket UserGuildMarkChanged(const uint32_t character_id,
                               const game::guild::GuildMark& mark) {
  OutPacket packet(opcode::Server::kUserGuildMarkChanged);
  packet.Encode4(character_id);
  packet.Encode2(mark.mark_bg);
  packet.Encode1(mark.mark_bg_color);
  packet.Encode2(mark.mark);
  packet.Encode1(mark.mark_color);
  return packet;
}

OutPacket UserDragonGlide(const uint32_t character_id,
                          const game::constants::DragonGlideMode mode,
                          const int32_t vehicle_id) {
  OutPacket packet(opcode::Server::kUserDragonGlide);
  packet.Encode4(character_id);
  packet.Encode4(std::to_underlying(mode));
  if (mode == game::constants::DragonGlideMode::kStart) {
    packet.Encode4(static_cast<uint32_t>(vehicle_id));
  }
  return packet;
}

OutPacket UserShowUpgradeTombEffect(const uint32_t character_id,
                                    const int32_t item_id, const int32_t x,
                                    const int32_t y) {
  OutPacket packet(opcode::Server::kUserShowUpgradeTombEffect);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.Encode4(static_cast<uint32_t>(x));
  packet.Encode4(static_cast<uint32_t>(y));
  return packet;
}

OutPacket UserRuneStoneAction(const uint32_t character_id, const bool end,
                              const int32_t vehicle) {
  OutPacket packet(opcode::Server::kRuneStoneActionAck);
  packet.Encode4(character_id);
  packet.Encode1(end ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(vehicle));
  return packet;
}

}  // namespace lonems::net::packets::user_remote
