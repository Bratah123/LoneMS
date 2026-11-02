#ifndef LONEMS_GAME_SKILL_EXPLORER_WARRIOR_FIGHTER_H_
#define LONEMS_GAME_SKILL_EXPLORER_WARRIOR_FIGHTER_H_

#include <cstdint>

#include "game/stat/temporary_stat.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// ComboCounter n - 1, 0 with Combo Attack off
[[nodiscard]] int32_t GetComboOrbs(const stat::TemporaryStats& temporary);
// Up to the most orbs the user's skills hold. Nothing with Combo Attack off
void AddComboOrbs(user::User& user, int32_t count);
// Never below no orbs, which leaves Combo Attack on
void SpendComboOrbs(user::User& user, int32_t count);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_WARRIOR_FIGHTER_H_
