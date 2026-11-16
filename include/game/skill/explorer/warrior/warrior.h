#ifndef LONEMS_GAME_SKILL_EXPLORER_WARRIOR_WARRIOR_H_
#define LONEMS_GAME_SKILL_EXPLORER_WARRIOR_WARRIOR_H_

#include <chrono>
#include <cstddef>
#include <cstdint>

#include "game/mob/mob_stat_flag.h"
#include "wz/skill_info.h"

namespace lonems::game::mob {
class Mob;
}  // namespace lonems::game::mob

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// NotDamaged n, which DecodeForLocal reads as a u16 and the client tests != 0
inline constexpr int32_t kNotDamagedActive = 1;

// Self Recovery's text, 1110000 and 51110000: hp and mp every 4 seconds
inline constexpr std::chrono::milliseconds kSelfRecoveryInterval{4000};
inline constexpr size_t kSelfRecoveryReadyValue = 0;

// The buffs Magic Crash and Smite Shield end on a mob
[[nodiscard]] mob::MobStatFlags GetMobBuffStats(const mob::Mob& mob);

void TickSelfRecovery(user::User& user, const wz::SkillEntry& skill,
                      int32_t level);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_WARRIOR_WARRIOR_H_
