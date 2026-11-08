#include "net/packets/skill_pet/skill_pet_packet.h"

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "game/skill_pet/skill_pet.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::skill_pet {

OutPacket SkillPetTransferField(const uint32_t character_id,
                                const game::skill_pet::SkillPet& pet) {
  OutPacket packet(opcode::Server::kSkillPetTransferField);
  packet.Encode4(character_id);
  packet.Encode4(pet.key);
  pet.Encode(packet);
  return packet;
}

OutPacket SkillPetMove(const uint32_t character_id, const uint32_t key,
                       const std::span<const uint8_t> raw_path) {
  OutPacket packet(opcode::Server::kSkillPetMove);
  packet.Encode4(character_id);
  packet.Encode4(key);
  packet.EncodeBuffer(raw_path);
  return packet;
}

OutPacket SkillPetAction(const uint32_t character_id, const uint32_t key,
                         const uint8_t type, const uint8_t action,
                         const std::string_view chat) {
  OutPacket packet(opcode::Server::kSkillPetAction);
  packet.Encode4(character_id);
  packet.Encode4(key);
  packet.Encode1(type);
  packet.Encode1(action);
  packet.EncodeStr(chat);
  return packet;
}

OutPacket SkillPetState(const uint32_t character_id, const uint32_t key,
                        const game::skill_pet::SkillPetState state) {
  OutPacket packet(opcode::Server::kSkillPetState);
  packet.Encode4(character_id);
  packet.Encode4(key);
  packet.Encode1(std::to_underlying(state));
  return packet;
}

}  // namespace lonems::net::packets::skill_pet
