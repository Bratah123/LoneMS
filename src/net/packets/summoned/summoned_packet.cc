#include "net/packets/summoned/summoned_packet.h"

#include <cstdint>
#include <span>

#include "game/character/avatar_look.h"
#include "game/character/character_data.h"
#include "game/summoned/summoned.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::summoned {

namespace {

using game::summoned::Summoned;

// CSummoned::OnAttack 0xD511F0 last u8: a battle record mark for the owner
// and no attack action for Arrow Illusion. Not traced further
constexpr uint8_t kUnknownSummonedAttackTrailer = 0;

// The facing bit and the target nibble of the summon action bytes
constexpr uint8_t kLeftBit = 0x80;
constexpr uint8_t kActionMask = 0x7F;
constexpr uint8_t kCountNibbleBits = 4;

uint8_t ActionByte(const bool left, const uint8_t action) {
  return static_cast<uint8_t>((left ? kLeftBit : 0) | (action & kActionMask));
}

void EncodeHeader(OutPacket& packet, const Summoned& summoned) {
  packet.Encode4(summoned.owner_id());
  packet.Encode4(summoned.id());
}

}  // namespace

OutPacket SummonedEnterField(const Summoned& summoned,
                             const game::character::CharacterData& owner,
                             const game::summoned::SummonedEnterType enter) {
  OutPacket packet(opcode::Server::kSummonedEnterField);
  EncodeHeader(packet, summoned);
  packet.Encode4(static_cast<uint32_t>(summoned.skill_id()));
  packet.Encode1(owner.character_stat().level);
  packet.Encode1(summoned.skill_level());
  if (game::summoned::IsAvatarLookSummonedSkill(summoned.skill_id())) {
    const game::character::AvatarLook look = owner.MakeAvatarLook();
    summoned.EncodeInitData(packet, enter, &look);
  } else {
    summoned.EncodeInitData(packet, enter, nullptr);
  }
  return packet;
}

OutPacket SummonedLeaveField(const Summoned& summoned,
                             const game::summoned::SummonedLeaveType leave) {
  OutPacket packet(opcode::Server::kSummonedLeaveField);
  EncodeHeader(packet, summoned);
  packet.Encode1(static_cast<uint8_t>(leave));
  return packet;
}

OutPacket SummonedMove(const Summoned& summoned,
                       const std::span<const uint8_t> raw_path) {
  OutPacket packet(opcode::Server::kSummonedMove);
  EncodeHeader(packet, summoned);
  packet.EncodeBuffer(raw_path);
  return packet;
}

OutPacket SummonedAttack(
    const Summoned& summoned, const uint8_t owner_level,
    const game::summoned::SummonedAttackRequest& accepted) {
  OutPacket packet(opcode::Server::kSummonedAttack);
  EncodeHeader(packet, summoned);
  packet.Encode1(owner_level);
  packet.Encode1(ActionByte(accepted.left, accepted.action));
  packet.Encode1(static_cast<uint8_t>(
      (accepted.target_count << kCountNibbleBits) | accepted.hit_count));
  for (const game::summoned::SummonedAttackTarget& target :
       accepted.target_list()) {
    packet.Encode4(target.mob_id);
    packet.Encode1(target.hit_action);
    for (const int32_t damage :
         std::span(target.damage).first(accepted.hit_count)) {
      packet.Encode4(static_cast<uint32_t>(damage));
    }
  }
  packet.Encode1(kUnknownSummonedAttackTrailer);
  return packet;
}

OutPacket SummonedSkill(const Summoned& summoned, const uint8_t action) {
  OutPacket packet(opcode::Server::kSummonedSkill);
  EncodeHeader(packet, summoned);
  packet.Encode1(ActionByte(summoned.left(), action));
  return packet;
}

OutPacket SummonedActionChange(const Summoned& summoned, const bool left,
                               const uint8_t action) {
  OutPacket packet(opcode::Server::kSummonedActionChange);
  EncodeHeader(packet, summoned);
  packet.Encode1(ActionByte(left, action));
  return packet;
}

OutPacket SummonedHit(const Summoned& summoned,
                      const game::summoned::SummonedHitRequest& hit) {
  OutPacket packet(opcode::Server::kSummonedHit);
  EncodeHeader(packet, summoned);
  packet.Encode1(static_cast<uint8_t>(hit.attack_index));
  packet.Encode4(static_cast<uint32_t>(hit.damage));
  if (hit.attack_index > game::summoned::kSummonedHitNoMob) {
    packet.Encode4(static_cast<uint32_t>(hit.mob_template_id));
    packet.Encode1(hit.left ? 1 : 0);
  }
  return packet;
}

OutPacket ForceSummonedRemove(const Summoned& summoned) {
  OutPacket packet(opcode::Server::kForceSummonedRemove);
  packet.Encode4(summoned.id());
  return packet;
}

OutPacket SummonedHPTagUpdate(const Summoned& summoned) {
  OutPacket packet(opcode::Server::kSummonedHPTagUpdate);
  EncodeHeader(packet, summoned);
  packet.Encode4(static_cast<uint32_t>(summoned.hp()));
  return packet;
}

OutPacket SummonedAttackDone(const Summoned& summoned, const bool stuck,
                             const uint32_t mob_id) {
  OutPacket packet(opcode::Server::kSummonedAttackDone);
  EncodeHeader(packet, summoned);
  packet.Encode1(stuck ? 1 : 0);
  packet.Encode4(mob_id);
  return packet;
}

OutPacket SummonedAssistAttackRequest(const Summoned& summoned) {
  OutPacket packet(opcode::Server::kSummonedAssistAttackRequest);
  EncodeHeader(packet, summoned);
  return packet;
}

}  // namespace lonems::net::packets::summoned
