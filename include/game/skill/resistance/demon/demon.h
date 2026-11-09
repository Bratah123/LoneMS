#ifndef LONEMS_GAME_SKILL_RESISTANCE_DEMON_DEMON_H_
#define LONEMS_GAME_SKILL_RESISTANCE_DEMON_DEMON_H_

#include <cstdint>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::combat {
struct AttackResult;
}  // namespace lonems::game::combat

namespace lonems::game::skill {

// The Demon Lash chain the attack key starts at 3100 and above
[[nodiscard]] bool IsDemonLashSkill(int32_t skill_id);
// Demon Fury is the CharacterStat MP: one LP 44, clamped to Max DF
void IncFury(user::User& user, int32_t amount);
[[nodiscard]] bool HitAny(const combat::AttackResult& result);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_RESISTANCE_DEMON_DEMON_H_
