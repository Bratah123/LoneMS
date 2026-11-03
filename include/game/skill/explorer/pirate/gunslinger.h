#ifndef LONEMS_GAME_SKILL_EXPLORER_PIRATE_GUNSLINGER_H_
#define LONEMS_GAME_SKILL_EXPLORER_PIRATE_GUNSLINGER_H_

#include <array>
#include <cstdint>

#include "game/skill/skill_id.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// The All Aboard crew in SpiritLink bit order (PDamageForPvM 0xD30710)
inline constexpr std::array<SkillId, 4> kAllAboardCrew = {
    SkillId::kValkyrieAllAboard15,
    SkillId::kValkyrieAllAboard16,
    SkillId::kValkyrieAllAboard17,
    SkillId::kValkyrieAllAboard18,
};

// SpiritLink bit 1 << (crew - 5210015) of each live All Aboard crew member
[[nodiscard]] int32_t GetLiveCrewBits(const user::User& user);

// SpiritLink from the live crew while Ahoy Mateys is learned, else its reset
void RebuildSpiritLink(user::User& user);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_PIRATE_GUNSLINGER_H_
