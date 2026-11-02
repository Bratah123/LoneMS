#ifndef LONEMS_GAME_SKILL_EXPLORER_WARRIOR_WARRIOR_H_
#define LONEMS_GAME_SKILL_EXPLORER_WARRIOR_WARRIOR_H_

#include <cstdint>

#include "game/mob/mob_stat_flag.h"

namespace lonems::game::mob {
class Mob;
}  // namespace lonems::game::mob

namespace lonems::game::skill {

// NotDamaged n, which DecodeForLocal reads as a u16 and the client tests != 0
inline constexpr int32_t kNotDamagedActive = 1;

// The buffs Magic Crash and Smite Shield end on a mob
[[nodiscard]] mob::MobStatFlags GetMobBuffStats(const mob::Mob& mob);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_WARRIOR_WARRIOR_H_
