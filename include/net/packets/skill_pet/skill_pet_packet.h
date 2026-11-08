#ifndef LONEMS_NET_PACKETS_SKILL_PET_SKILL_PET_PACKET_H_
#define LONEMS_NET_PACKETS_SKILL_PET_SKILL_PET_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "game/skill_pet/skill_pet.h"
#include "net/packet.h"

namespace lonems::net::packets::skill_pet {

// OnSkillPetTrensferField (local 0x14A5630, remote 0x15694B0), LP 526
[[nodiscard]] OutPacket SkillPetTransferField(
    uint32_t character_id, const game::skill_pet::SkillPet& pet);
// CSkillPet::OnMove 0x609570 (LP 521): the path as the client sent it
[[nodiscard]] OutPacket SkillPetMove(uint32_t character_id, uint32_t key,
                                     std::span<const uint8_t> raw_path);
// CSkillPet::OnAction 0x60BE00 (LP 522)
[[nodiscard]] OutPacket SkillPetAction(uint32_t character_id, uint32_t key,
                                       uint8_t type, uint8_t action,
                                       std::string_view chat);
// CSkillPet::OnState 0x60BDE0 (LP 523)
[[nodiscard]] OutPacket SkillPetState(uint32_t character_id, uint32_t key,
                                      game::skill_pet::SkillPetState state);

}  // namespace lonems::net::packets::skill_pet

#endif  // LONEMS_NET_PACKETS_SKILL_PET_SKILL_PET_PACKET_H_
