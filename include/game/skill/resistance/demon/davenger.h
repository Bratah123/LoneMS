#ifndef LONEMS_GAME_SKILL_RESISTANCE_DEMON_DAVENGER_H_
#define LONEMS_GAME_SKILL_RESISTANCE_DEMON_DAVENGER_H_

#include <cstdint>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// LifeTidal n 3 with extra 0 = max HP, one LP 45 when it changed
void SetHpBaseDamage(user::User& user);
// 30010230 x, less 31220044 x at 3122 (CUserLocal::OnTemporaryStatChanged)
[[nodiscard]] int32_t GetOverloadCap(const user::User& user);
[[nodiscard]] int32_t GetOverload(const user::User& user);
// OverloadCount clamped to 0 .. the cap, 0 resets it. One LP 45 or 46
void SetOverload(user::User& user, int32_t count);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_RESISTANCE_DEMON_DAVENGER_H_
