#ifndef LONEMS_GAME_COMBAT_ADD_ATTACK_H_
#define LONEMS_GAME_COMBAT_ADD_ATTACK_H_

#include <chrono>
#include <cstdint>

#include "game/combat/attack_handler.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::combat {

// DoActiveAddAttackAfterSkill 0x1557A76: type 1 melees with no cost check
inline constexpr int32_t kAddAttackTypeMeleeNoConsume = 1;

// CAddAttackAfterSkill::SetAddSkill 0x4A7470, kept in the chain's SkillValues
void OpenAddAttack(user::User& user, int32_t chain_skill_id, int32_t skill_id,
                   std::chrono::milliseconds window);
// The follow-up the ticket allows, free, once within its window
[[nodiscard]] AttackGate TakeAddAttack(
    user::User& user, int32_t chain_skill_id, int32_t skill_id,
    std::chrono::steady_clock::time_point now);

// True when the accepted attack that threw this rush bomb paid for it
using PaidGrenadeFunction = bool (*)(user::User& user, int32_t skill_id,
                                     std::chrono::steady_clock::time_point now);
// Static init only
void RegisterPaidGrenade(int32_t skill_id, PaidGrenadeFunction take);
// Takes the throw's ticket. False for a grenade that pays its own cost
[[nodiscard]] bool TakePaidGrenade(user::User& user, int32_t skill_id,
                                   std::chrono::steady_clock::time_point now);

// CAddAttackAfterSkill::ResetAddSkill 0x4A6CF0, CP 458: the parent cools down
void ResetAddAttack(user::User& user, int32_t skill_id,
                    std::chrono::steady_clock::time_point now);

}  // namespace lonems::game::combat

#endif  // LONEMS_GAME_COMBAT_ADD_ATTACK_H_
