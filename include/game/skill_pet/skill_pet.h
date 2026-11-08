#ifndef LONEMS_GAME_SKILL_PET_SKILL_PET_H_
#define LONEMS_GAME_SKILL_PET_SKILL_PET_H_

#include <chrono>
#include <cstdint>

#include "net/packet.h"

namespace lonems::game::skill_pet {

// CSkillPet::SetState 0x60B480: 2 hides it with the vanish animation
enum class SkillPetState : uint8_t {
  kShown = 1,
  kHidden = 2,
};

// A per-user CSkillPet others see, keyed in the owner's CUser ZMap
struct SkillPet {
  uint32_t key = 0;
  // The skill whose Skill.wz skillpet node draws it (GetSkillPetUOL 0xCE3AD0)
  int32_t template_id = 0;
  SkillPetState state = SkillPetState::kShown;
  int16_t x = 0;
  int16_t y = 0;
  uint8_t move_action = 0;
  int16_t foothold = 0;
  std::chrono::steady_clock::time_point last_action_at;
  // The NPC it stands for in quest demands and talk, 0 for none
  int32_t npc_template_id = 0;

  // CSkillPet::Init 0x60BF60, after the key
  void Encode(net::OutPacket& packet) const;
};

}  // namespace lonems::game::skill_pet

#endif  // LONEMS_GAME_SKILL_PET_SKILL_PET_H_
