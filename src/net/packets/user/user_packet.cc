#include "net/packets/user/user_packet.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/field/pool/field_attack_obj_pool.h"
#include "game/skill/skill.h"
#include "game/stat/temporary_stat.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::user {

namespace {

// CUserLocal::OnSkillCooltimeSet 0x1499F20 reads this many (skill, s) pairs
constexpr uint32_t kOneSkillCooltime = 1;

// CUserLocal::OnSeverAckMobZoneStateChange 0x148BEA0 reads this u8, unused
constexpr uint8_t kMobZoneStateAck = 1;

// CUserLocal::SendBlinkLgihtEffectRequest 0x1532A10 writes 0, OnEffect drops it
constexpr uint8_t kUnusedSkillSpecialByte = 0;

// CUserLocal::OnB2BodyResult 0x14DAEB5: the u16 body count, 0 returns
constexpr uint16_t kOneB2Body = 1;
// OnB2BodyResult 0x14DAF29 reads this u8 per type 4 body and drops it
constexpr uint8_t kUnknownB2BodyResultFlag = 0;

// CUserLocal::OnTutorMsg 0x14AE418: 1 reads a hint index, 0 a text balloon
enum class TutorMsgType : uint8_t {
  kText = 0,
  kHint = 1,
};

}  // namespace

OutPacket UserChat(const UserChatMessage& message) {
  OutPacket packet(opcode::Server::kUserChat);
  packet.Encode4(message.character_id);
  packet.Encode1(message.admin ? 1 : 0);
  packet.EncodeStr(message.text);
  packet.Encode1(message.only_balloon ? 1 : 0);
  packet.Encode1(message.show_world_name ? 1 : 0);
  packet.Encode1(message.world_id);
  return packet;
}

OutPacket UserEffectRemote(const uint32_t character_id,
                           const UserEffectType type) {
  OutPacket packet(opcode::Server::kUserEffectRemote);
  packet.Encode4(character_id);
  packet.Encode1(static_cast<uint8_t>(type));
  return packet;
}

OutPacket UserEffectLocal(const UserEffectType type) {
  OutPacket packet(opcode::Server::kUserEffectLocal);
  packet.Encode1(static_cast<uint8_t>(type));
  return packet;
}

OutPacket UserEffectLocalQuest(const std::span<const QuestEffectItem> items) {
  OutPacket packet(opcode::Server::kUserEffectLocal);
  packet.Encode1(static_cast<uint8_t>(UserEffectType::kQuest));
  packet.Encode1(static_cast<uint8_t>(items.size()));
  for (const QuestEffectItem& item : items) {
    packet.Encode4(static_cast<uint32_t>(item.item_id));
    packet.Encode4(static_cast<uint32_t>(item.count));
  }
  return packet;
}

OutPacket UserEffectLocalPet(const game::pet::PetEffect effect,
                             const uint8_t slot) {
  OutPacket packet = UserEffectLocal(UserEffectType::kPet);
  packet.Encode1(static_cast<uint8_t>(effect));
  packet.Encode4(slot);
  return packet;
}

OutPacket UserEffectRemotePet(const uint32_t character_id,
                              const game::pet::PetEffect effect,
                              const uint8_t slot) {
  OutPacket packet = UserEffectRemote(character_id, UserEffectType::kPet);
  packet.Encode1(static_cast<uint8_t>(effect));
  packet.Encode4(slot);
  return packet;
}

OutPacket UserEffectLocalIncDecHpRegen(const int32_t amount) {
  OutPacket packet = UserEffectLocal(UserEffectType::kIncDecHpRegenEffect);
  packet.Encode4(static_cast<uint32_t>(amount));
  return packet;
}

OutPacket UserEffectRemoteIncDecHpRegen(const uint32_t character_id,
                                        const int32_t amount) {
  OutPacket packet =
      UserEffectRemote(character_id, UserEffectType::kIncDecHpRegenEffect);
  packet.Encode4(static_cast<uint32_t>(amount));
  return packet;
}

OutPacket UserEffectLocalSkillAffected(const int32_t skill_id,
                                       const int32_t level) {
  OutPacket packet = UserEffectLocal(UserEffectType::kSkillAffected);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(static_cast<uint8_t>(level));
  return packet;
}

OutPacket UserEffectLocalPassiveToggle(const int32_t skill_id,
                                       const int32_t character_level,
                                       const int32_t skill_level,
                                       const bool show) {
  OutPacket packet = UserEffectLocal(UserEffectType::kSkillUse);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(static_cast<uint8_t>(character_level));
  packet.Encode1(static_cast<uint8_t>(skill_level));
  packet.Encode1(show ? 1 : 0);
  return packet;
}

OutPacket UserEffectRemotePassiveToggle(const uint32_t character_id,
                                        const int32_t skill_id,
                                        const int32_t character_level,
                                        const int32_t skill_level,
                                        const bool show) {
  OutPacket packet = UserEffectRemote(character_id, UserEffectType::kSkillUse);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(static_cast<uint8_t>(character_level));
  packet.Encode1(static_cast<uint8_t>(skill_level));
  packet.Encode1(show ? 1 : 0);
  return packet;
}

OutPacket UserEffectRemoteSkillUse(const uint32_t character_id,
                                   const int32_t skill_id,
                                   const int32_t character_level,
                                   const std::optional<int32_t> skill_level,
                                   const std::span<const int32_t> tail) {
  OutPacket packet = UserEffectRemote(character_id, UserEffectType::kSkillUse);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(static_cast<uint8_t>(character_level));
  if (skill_level) {
    packet.Encode1(static_cast<uint8_t>(*skill_level));
  }
  for (const int32_t value : tail) {
    packet.Encode4(static_cast<uint32_t>(value));
  }
  return packet;
}

OutPacket UserEffectRemoteChainsOfHell(const uint32_t character_id,
                                       const int32_t skill_id,
                                       const int32_t character_level,
                                       const int32_t skill_level,
                                       const bool facing_left,
                                       const uint32_t mob_id) {
  OutPacket packet = UserEffectRemote(character_id, UserEffectType::kSkillUse);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(static_cast<uint8_t>(character_level));
  packet.Encode1(static_cast<uint8_t>(skill_level));
  packet.Encode1(facing_left ? 1 : 0);
  packet.Encode4(mob_id);
  return packet;
}

OutPacket UserEffectRemoteSkillSpecial(const uint32_t character_id,
                                       const int32_t skill_id,
                                       const int32_t skill_level,
                                       const std::span<const int32_t> tail) {
  OutPacket packet =
      UserEffectRemote(character_id, UserEffectType::kSkillSpecial);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(static_cast<uint8_t>(skill_level));
  packet.Encode1(kUnusedSkillSpecialByte);
  for (const int32_t value : tail) {
    packet.Encode4(static_cast<uint32_t>(value));
  }
  return packet;
}

OutPacket UserEffectRemoteSkillAffected(const uint32_t character_id,
                                        const int32_t skill_id,
                                        const int32_t level) {
  OutPacket packet =
      UserEffectRemote(character_id, UserEffectType::kSkillAffected);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(static_cast<uint8_t>(level));
  return packet;
}

namespace {

void EncodeSkillAffectedSelect(OutPacket& packet,
                               const SkillAffectedSelect& effect) {
  packet.Encode4(static_cast<uint32_t>(effect.select));
  packet.Encode4(static_cast<uint32_t>(effect.suffix));
  packet.Encode4(static_cast<uint32_t>(effect.skill_id));
  packet.Encode1(static_cast<uint8_t>(effect.level));
  packet.Encode1(effect.special ? 1 : 0);
}

}  // namespace

OutPacket UserEffectLocalSkillAffectedSelect(
    const SkillAffectedSelect& effect) {
  OutPacket packet = UserEffectLocal(UserEffectType::kSkillAffectedSelect);
  EncodeSkillAffectedSelect(packet, effect);
  return packet;
}

OutPacket UserEffectRemoteSkillAffectedSelect(
    const uint32_t character_id, const SkillAffectedSelect& effect) {
  OutPacket packet =
      UserEffectRemote(character_id, UserEffectType::kSkillAffectedSelect);
  EncodeSkillAffectedSelect(packet, effect);
  return packet;
}

OutPacket UserEffectLocalReserved(const bool screen_coord, const int32_t r_x,
                                  const int32_t r_y,
                                  const std::string_view scene) {
  OutPacket packet = UserEffectLocal(UserEffectType::kReservedEffect);
  packet.Encode1(screen_coord ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(r_x));
  packet.Encode4(static_cast<uint32_t>(r_y));
  packet.EncodeStr(scene);
  return packet;
}

OutPacket UserEffectLocalAvatarOriented(const std::string_view path) {
  OutPacket packet = UserEffectLocal(UserEffectType::kAvatarOriented);
  packet.EncodeStr(path);
  return packet;
}

OutPacket UserChatMsg(const ChatLogType type, const std::string_view text) {
  OutPacket packet(opcode::Server::kUserChatMsg);
  packet.Encode2(static_cast<uint16_t>(type));
  packet.EncodeStr(text);
  return packet;
}

OutPacket SkillCooltimeSet(const int32_t skill_id, const int32_t seconds) {
  OutPacket packet(opcode::Server::kSkillCooltimeSet);
  packet.Encode4(kOneSkillCooltime);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode4(static_cast<uint32_t>(seconds));
  return packet;
}

OutPacket ChangeLarknessStack(const game::stat::LarknessState& state) {
  OutPacket packet(opcode::Server::kChangeLarknessStack);
  state.EncodeStack(packet);
  return packet;
}

OutPacket UserSeverAckMobZoneStateChange() {
  OutPacket packet(opcode::Server::kUserSeverAckMobZoneStateChange);
  packet.Encode1(kMobZoneStateAck);
  return packet;
}

OutPacket DodgeSkillReady() {
  return OutPacket(opcode::Server::kDodgeSkillReady);
}

OutPacket SetFlipTheCoinEnabled(const bool enabled) {
  OutPacket packet(opcode::Server::kSetFlipTheCoinEnabled);
  packet.Encode1(enabled ? 1 : 0);
  return packet;
}

OutPacket UserRequestExJablin() {
  return OutPacket(opcode::Server::kUserRequestExJablin);
}

OutPacket UserFinalAttackRequest(const game::skill::FinalAttackGrant& grant) {
  OutPacket packet(opcode::Server::kUserFinalAttackRequest);
  packet.Encode4(static_cast<uint32_t>(grant.source_skill_id));
  packet.Encode4(static_cast<uint32_t>(grant.skill_id));
  packet.Encode4(static_cast<uint32_t>(grant.weapon_type));
  packet.Encode4(static_cast<uint32_t>(grant.delay));
  packet.Encode4(grant.target);
  if (game::skill::HasFinalAttackGrantPoint(grant.skill_id)) {
    packet.Encode1(grant.point.left ? 1 : 0);
    packet.Encode2(static_cast<uint16_t>(grant.point.x));
    packet.Encode2(static_cast<uint16_t>(grant.point.y));
  }
  return packet;
}

OutPacket UserOpenUI(const uint16_t ui_type) {
  OutPacket packet(opcode::Server::kUserOpenUI);
  packet.Encode2(ui_type);
  return packet;
}

OutPacket ModComboResponse(const int32_t combo) {
  OutPacket packet(opcode::Server::kModCombo);
  packet.Encode4(static_cast<uint32_t>(combo));
  return packet;
}

OutPacket IncComboResponseByComboRecharge(const int32_t combo) {
  OutPacket packet(opcode::Server::kIncComboByComboRecharge);
  packet.Encode4(static_cast<uint32_t>(combo));
  return packet;
}

OutPacket UserHireTutor(const bool hire) {
  OutPacket packet(opcode::Server::kUserHireTutor);
  packet.Encode1(hire ? 1 : 0);
  return packet;
}

OutPacket UserTutorHint(const int32_t hint, const int32_t duration_ms) {
  OutPacket packet(opcode::Server::kUserTutorMsg);
  packet.Encode1(static_cast<uint8_t>(TutorMsgType::kHint));
  packet.Encode4(static_cast<uint32_t>(hint));
  packet.Encode4(static_cast<uint32_t>(duration_ms));
  return packet;
}

OutPacket UserTutorSay(const std::string_view text, const int32_t width,
                       const int32_t duration_ms) {
  OutPacket packet(opcode::Server::kUserTutorMsg);
  packet.Encode1(static_cast<uint8_t>(TutorMsgType::kText));
  packet.EncodeStr(text);
  packet.Encode4(static_cast<uint32_t>(width));
  packet.Encode4(static_cast<uint32_t>(duration_ms));
  return packet;
}

OutPacket UserB2BodyResult(const uint32_t owner_id, const int32_t field_id,
                           const game::field::B2BodyRequest& body,
                           const int32_t life_ms) {
  OutPacket packet(opcode::Server::kUserB2BodyResult);
  packet.Encode2(static_cast<uint16_t>(body.type));
  packet.Encode4(owner_id);
  packet.Encode4(static_cast<uint32_t>(field_id));
  packet.Encode2(kOneB2Body);
  packet.Encode1(kUnknownB2BodyResultFlag);
  packet.Encode2(static_cast<uint16_t>(body.x));
  packet.Encode2(static_cast<uint16_t>(body.y));
  packet.Encode4(static_cast<uint32_t>(life_ms));
  packet.Encode2(body.density);
  packet.Encode2(body.friction);
  packet.Encode2(body.restitution);
  packet.Encode4(static_cast<uint32_t>(body.skill_id));
  packet.Encode1(body.left ? 1 : 0);
  // 0x14DB872 sets vx as sent, where the owner's 0x8788DD signs it by facing
  packet.Encode4(static_cast<uint32_t>(body.left ? -body.vx : body.vx));
  packet.Encode4(static_cast<uint32_t>(body.vy));
  return packet;
}

}  // namespace lonems::net::packets::user
