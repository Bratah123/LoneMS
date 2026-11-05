#include "net/packets/wvs_context/character_potential_packet.h"

#include <cstdint>

#include "game/character/character_records.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

namespace {

// 0x16D66F3: nonzero calls SetExclRequestSent(0)
constexpr uint8_t kNoExclUnlock = 0;
constexpr uint8_t kExclUnlock = 1;
// 0x16D6707: zero reads nothing more
constexpr uint8_t kNoLineSet = 0;
constexpr uint8_t kLineSet = 1;

}  // namespace

OutPacket CharacterPotentialSet(
    const game::character::CharacterPotentialSkill& line,
    const bool excl_unlock, const bool update_passive) {
  OutPacket packet(opcode::Server::kCharacterPotentialSet);
  packet.Encode1(excl_unlock ? kExclUnlock : kNoExclUnlock);
  packet.Encode1(kLineSet);
  packet.Encode2(line.pos);
  packet.Encode4(static_cast<uint32_t>(line.skill_id));
  packet.Encode2(line.skill_level);
  packet.Encode2(line.grade);
  packet.Encode1(update_passive ? 1 : 0);
  return packet;
}

OutPacket CharacterPotentialSetUnlock() {
  OutPacket packet(opcode::Server::kCharacterPotentialSet);
  packet.Encode1(kExclUnlock);
  packet.Encode1(kNoLineSet);
  return packet;
}

OutPacket CharacterPotentialResetAll() {
  OutPacket packet(opcode::Server::kCharacterPotentialReset);
  packet.Encode1(static_cast<uint8_t>(CharacterPotentialResetType::kAll));
  return packet;
}

OutPacket CharacterPotentialResetByPos(const uint8_t pos) {
  OutPacket packet(opcode::Server::kCharacterPotentialReset);
  packet.Encode1(static_cast<uint8_t>(CharacterPotentialResetType::kByPos));
  packet.Encode2(pos);
  return packet;
}

OutPacket CharacterHonorExp(const int32_t honor_exp) {
  OutPacket packet(opcode::Server::kCharacterHonorExp);
  packet.Encode4(static_cast<uint32_t>(honor_exp));
  return packet;
}

OutPacket CharacterHonorGift(const CharacterHonorGiftType type,
                             const int32_t count) {
  OutPacket packet(opcode::Server::kCharacterHonorGift);
  packet.Encode4(static_cast<uint32_t>(type));
  packet.Encode4(static_cast<uint32_t>(count));
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
