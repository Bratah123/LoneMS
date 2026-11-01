#ifndef LONEMS_GAME_SKILL_EXPLORER_EXPLORER_H_
#define LONEMS_GAME_SKILL_EXPLORER_EXPLORER_H_

#include <cstdint>

#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// BasicStatUp n is the percent BasicStat::SetFrom adds to each base stat
void ApplyMapleWarrior(user::User& user, const wz::SkillEntry& skill,
                       int32_t level);
// IndieDamR and IndieMaxDamageOver, the damage cap CalcDamage adds
void ApplyEpicAdventure(user::User& user, const wz::SkillEntry& skill,
                        int32_t level);
// Ends every disease a mob skill put on the user
void CureMobDiseases(user::User& user);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_EXPLORER_H_
