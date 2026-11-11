#ifndef LONEMS_GAME_SKILL_HEROES_MERCEDES_MERCEDES_H_
#define LONEMS_GAME_SKILL_HEROES_MERCEDES_MERCEDES_H_

#include <cstddef>
#include <cstdint>

#include "game/skill/skill_id.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

inline constexpr size_t kIgnisPreviousStackValue = 0;
inline constexpr size_t kIgnisPreviousStackDeadline = 1;

[[nodiscard]] int32_t MercedesLearnedX(const user::User& user, SkillId id);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_HEROES_MERCEDES_MERCEDES_H_
