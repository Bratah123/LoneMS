#ifndef LONEMS_GAME_SKILL_ZERO_ZERO_BOOK_H_
#define LONEMS_GAME_SKILL_ZERO_ZERO_BOOK_H_

#include <chrono>
#include <cstdint>

#include "game/combat/combat.h"
#include "game/combat/grenade.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// is_zero_alpha_skill 0xC6D630 for a book skill, else the form that attacked
[[nodiscard]] bool IsZeroAlphaAttack(const user::User& user,
                                     const combat::AttackRequest& request);
// is_zero_beta_skill 0xC6D6A0 for a book skill, else the form that attacked
[[nodiscard]] bool IsZeroBetaAttack(const user::User& user,
                                    const combat::AttackRequest& request);

// CP 259 from CGrenade::Update 0x8DA3C0: a 101120205 twister's Shock Field
void OnUserCreateAuraByGrenade(
    user::User& user, const combat::CreateAuraByGrenadeRequest& request,
    std::chrono::steady_clock::time_point now);
// CP 260 from 0x148F050: Wind Striker sets a Wind Cutter twister walking
[[nodiscard]] bool OnUserSetMoveGrenade(
    user::User& user, const combat::SetMoveGrenadeRequest& request,
    std::chrono::steady_clock::time_point now);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_ZERO_ZERO_BOOK_H_
