#include "net/packets/user/user_remote_packet.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

#include "game/combat/combat.h"
#include "game/guild/guild_mark.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::user_remote {

namespace {

// CUserRemote::OnAttack 0x1577640 first u8. Only non-targeting shoot reads it
constexpr uint8_t kUnknownRemoteAttackFlag = 0;
// CUserRemote::OnAttack 0x1577640 option bytes. 0 adds no optional block
constexpr uint8_t kRemoteAttackNoOption = 0;
constexpr uint8_t kRemoteAttackNoOption2 = 0;
// CUserRemote::OnAttack 0x1577640 u32 after the options, reader not traced
constexpr uint32_t kUnknownRemoteAttackValue = 0;
// CUserRemote::OnAttack 0x1577640 reads a u8 (and a u32 when set) for these
constexpr std::array<int32_t, 3> kRemoteAttackPassiveSkills = {
    40021185, 42001006, 80011067};
constexpr uint8_t kNoRemoteAttackPassiveLevel = 0;
// CUserRemote::OnAttack 0x1577640 reads speed and targets up to this action
constexpr uint16_t kMaxRemoteAttackAction = 0x461;
// CUserRemote::OnAttack 0x1577640 u8 before each line -> ATTACKINFO +88
constexpr uint8_t kRemoteAttackNotCritical = 0;
constexpr uint8_t kRemoteAttackCritical = 1;
// GetAdvancedBullet / AttackCountHyperSkill 0xC6CDA0 / 0xC6CDD0 ids
constexpr std::array<int32_t, 62> kRemoteShootHyperCountSkills = {
    1120017,   1121008,   1221009,   1221011,   2121003,   2121006,  2221006,
    3121015,   3121020,   3221017,   4121013,   4221007,   4331000,  4341009,
    5121007,   5121016,   5121017,   5121020,   5221016,   5320011,  5321000,
    5321004,   5321012,   5721061,   5721064,   11121103,  11121203, 12000026,
    12100028,  12110028,  12120010,  12120011,  13121002,  14121002, 15111022,
    15120003,  15121002,  21120005,  21120006,  21121013,  22181002, 25121005,
    31111005,  31121001,  35121016,  41121001,  41121002,  41121009, 42121000,
    51121007,  51121008,  61121100,  61121201,  65121007,  65121008, 65121101,
    112101009, 112111004, 112120000, 112120001, 112120002, 112120003};
// The hyper level LP 532 reads. 0 adds no skill id and no extra projectiles
constexpr uint8_t kNoRemoteShootHyperLevel = 0;
// CUserRemote::OnAttack 0x1577640 reads the keydown time for these
constexpr std::array<int32_t, 4> kRemoteKeydownTimeSkills = {
    2321001, 2221052, 11121052, 12121054};
// CUserRemote::OnAttack 0x1577640 keydown rect move when none was sent
constexpr int16_t kNoRemoteRectMove = 0;

// CUserRemote::OnHit 0x1578FA0 u8 after the damage, a critical mark
constexpr uint8_t kRemoteHitNotCritical = 0;
// CUserRemote::OnHit 0x1578FA0 u32 after the mob id, never read
constexpr uint32_t kUnknownRemoteHitValue = 0;
// CUserRemote::OnHit 0x1578FA0 stance flags: bit 0 adds the stance skill id
constexpr uint8_t kRemoteHitStanceSkillFlag = 0x01;
// CUserRemote::OnHit 0x1578FA0 reads a skill id after damage -1
constexpr int32_t kRemoteHitMissDamage = -1;
constexpr int32_t kNoRemoteHitMissSkill = 0;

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
    case game::combat::AttackType::kMelee:
      break;
  }
  return opcode::Server::kUserMeleeAttack;
}

uint16_t ActionWord(const uint16_t action, const bool left) {
  return static_cast<uint16_t>(action | (left ? 1U << kLeftShift : 0U));
}

}  // namespace

OutPacket UserAttack(const RemoteAttacker& attacker,
                     const game::combat::AttackRequest& request) {
  OutPacket packet(AttackOpcode(request.type));
  packet.Encode4(attacker.character_id);
  packet.Encode1(kUnknownRemoteAttackFlag);
  packet.Encode1(static_cast<uint8_t>(
      (request.target_count << kTargetCountShift) | request.hit_count));
  packet.Encode1(attacker.level);
  packet.Encode1(request.skill_level);
  if (request.skill_level != 0) {
    packet.Encode4(static_cast<uint32_t>(request.skill_id));
  }
  if (request.type == game::combat::AttackType::kShoot &&
      std::ranges::contains(kRemoteShootHyperCountSkills, request.skill_id)) {
    packet.Encode1(kNoRemoteShootHyperLevel);
  }
  if (std::ranges::contains(kRemoteAttackPassiveSkills, request.skill_id)) {
    packet.Encode1(kNoRemoteAttackPassiveLevel);
  }
  packet.Encode1(kRemoteAttackNoOption);
  packet.Encode1(kRemoteAttackNoOption2);
  packet.Encode4(kUnknownRemoteAttackValue);
  packet.Encode2(ActionWord(request.action, request.left));
  if (request.action > kMaxRemoteAttackAction) {
    return packet;
  }
  packet.Encode1(request.action_type);
  packet.Encode1(request.attack_speed);
  packet.Encode4(static_cast<uint32_t>(attacker.bullet_item_id));
  for (const game::combat::AttackTarget& target : request.target_list()) {
    packet.Encode4(target.mob_id);
    if (target.mob_id == 0) {
      continue;
    }
    packet.Encode1(target.hit_action);
    packet.Encode1(target.foreground_action != 0 ? 1 : 0);
    packet.Encode1(target.alone != 0 ? 1 : 0);
    packet.Encode2(target.delay);
    for (uint8_t hit = 0; hit < request.hit_count; ++hit) {
      packet.Encode1(target.critical[hit] ? kRemoteAttackCritical
                                          : kRemoteAttackNotCritical);
      packet.Encode4(static_cast<uint32_t>(target.damage[hit]));
    }
  }
  if (std::ranges::contains(kRemoteKeydownTimeSkills, request.skill_id)) {
    packet.Encode4(request.keydown);
  }
  if (game::combat::IsKeydownRectMoveSkill(request.skill_id)) {
    packet.Encode2(static_cast<uint16_t>(kNoRemoteRectMove));
    packet.Encode2(static_cast<uint16_t>(kNoRemoteRectMove));
  }
  return packet;
}

OutPacket UserHit(const uint32_t character_id,
                  const game::combat::HitRequest& hit, const int32_t damage) {
  OutPacket packet(opcode::Server::kUserHit);
  packet.Encode4(character_id);
  packet.Encode1(static_cast<uint8_t>(hit.attack_index));
  packet.Encode4(static_cast<uint32_t>(damage));
  packet.Encode1(kRemoteHitNotCritical);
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
    const bool has_stance = hit.stance_skill_id != 0;
    packet.Encode1(has_stance ? kRemoteHitStanceSkillFlag : 0);
    if (has_stance) {
      packet.Encode4(static_cast<uint32_t>(hit.stance_skill_id));
    }
  }
  packet.Encode4(static_cast<uint32_t>(damage));
  if (damage == kRemoteHitMissDamage) {
    packet.Encode4(kNoRemoteHitMissSkill);
  }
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

OutPacket UserSkillCancel(const uint32_t character_id, const int32_t skill_id) {
  OutPacket packet(opcode::Server::kUserSkillCancel);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  return packet;
}

OutPacket UserHitByCounter(const uint32_t character_id, const int32_t damage) {
  OutPacket packet(opcode::Server::kUserHitByCounter);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(damage));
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

}  // namespace lonems::net::packets::user_remote
