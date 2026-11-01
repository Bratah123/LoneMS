#ifndef LONEMS_GAME_SKILL_EXPLORER_WARRIOR_H_
#define LONEMS_GAME_SKILL_EXPLORER_WARRIOR_H_

#include <cstdint>

#include "game/mob/mob_stat_flag.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::mob {
class Mob;
}  // namespace lonems::game::mob

namespace lonems::game::skill {

// NotDamaged n, which DecodeForLocal reads as a u16 and the client tests != 0
inline constexpr int32_t kNotDamagedActive = 1;

// The buffs Magic Crash and Smite Shield end on a mob
[[nodiscard]] mob::MobStatFlags GetMobBuffStats(const mob::Mob& mob);

// BasicStatUp n is the percent BasicStat::SetFrom adds to each base stat
void ApplyMapleWarrior(user::User& user, const wz::SkillEntry& skill,
                       int32_t level);
// IndieDamR and IndieMaxDamageOver, the damage cap CalcDamage adds
void ApplyEpicAdventure(user::User& user, const wz::SkillEntry& skill,
                        int32_t level);
// Ends every disease a mob skill put on the user
void CureMobDiseases(user::User& user);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_WARRIOR_H_
