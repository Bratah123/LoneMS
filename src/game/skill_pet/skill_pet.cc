#include "game/skill_pet/skill_pet.h"

#include <cstdint>
#include <utility>

#include "net/packet.h"

namespace lonems::game::skill_pet {

void SkillPet::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(template_id));
  packet.Encode1(std::to_underlying(state));
  packet.Encode2(static_cast<uint16_t>(x));
  packet.Encode2(static_cast<uint16_t>(y));
  packet.Encode1(move_action);
  packet.Encode2(static_cast<uint16_t>(foothold));
}

}  // namespace lonems::game::skill_pet
