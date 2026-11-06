#ifndef LONEMS_GAME_SKILL_EXPLORER_PIRATE_CANNON_SHOOTER_H_
#define LONEMS_GAME_SKILL_EXPLORER_PIRATE_CANNON_SHOOTER_H_

#include <cstdint>

#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// The skill's indie stats, each one its key sets above zero
void ApplyMonkeyMagic(user::User& user, const wz::SkillEntry& skill,
                      int32_t level);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_PIRATE_CANNON_SHOOTER_H_
