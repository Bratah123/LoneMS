#ifndef LONEMS_GAME_COMBAT_ADD_ATTACK_H_
#define LONEMS_GAME_COMBAT_ADD_ATTACK_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::wz {
class SkillEntry;
}  // namespace lonems::wz

namespace lonems::game::combat {

inline constexpr auto kAddAttackLinkWindow = std::chrono::seconds(3);

void NoteAddAttackLink(user::User& user, int32_t chain_skill_id,
                       const wz::SkillEntry* skill,
                       std::chrono::steady_clock::time_point now);
[[nodiscard]] bool TakeAddAttackLink(user::User& user, int32_t chain_skill_id,
                                     int32_t skill_id,
                                     std::chrono::steady_clock::time_point now);

// DoActiveAddAttackAfterSkill 0x1557A76: type 1 melees with no cost check
inline constexpr int32_t kAddAttackTypeMeleeNoConsume = 1;
// DoActiveAddAttackAfterSkill 0x1557A53: type 2 shoots, type 3 casts, no cost
inline constexpr int32_t kAddAttackTypeShootNoConsume = 2;
inline constexpr int32_t kAddAttackTypeMagicNoConsume = 3;

// DoActiveAddAttackAfterSkill 0x15577D7: the ids it may send for follow_up
[[nodiscard]] std::span<const int32_t> AddAttackSwaps(int32_t follow_up);
// SetAddSkill 0x4A7470: one ticket for every learned follow-up, replaced
void OpenAddAttackFollowUps(user::User& user, int32_t chain_skill_id,
                            int32_t parent_skill_id,
                            std::chrono::milliseconds window);
// True once for a listed follow-up or its swap. A wrong id keeps the ticket
[[nodiscard]] bool TakeAddAttackFollowUp(
    user::User& user, int32_t chain_skill_id, int32_t skill_id,
    std::chrono::steady_clock::time_point now);

// CAddAttackAfterSkill::SetAddSkill 0x4A7470, kept in the chain's SkillValues
void OpenAddAttack(user::User& user, int32_t chain_skill_id, int32_t skill_id,
                   std::chrono::milliseconds window);
// The same ticket for a client-sent follow-up that has no WZ addAttack
void OpenFollowUpAttack(user::User& user, int32_t chain_skill_id,
                        int32_t follow_up_skill_id,
                        std::chrono::milliseconds window);
// The follow-up the ticket allows, free, once within its window
[[nodiscard]] AttackGate TakeAddAttack(
    user::User& user, int32_t chain_skill_id, int32_t skill_id,
    std::chrono::steady_clock::time_point now);

// The reach of the accepted attack that paid this rush bomb, else nullopt
using PaidGrenadeFunction =
    std::optional<AttackReach> (*)(user::User& user, int32_t skill_id,
                                   std::chrono::steady_clock::time_point now);
// Static init only
void RegisterPaidGrenade(int32_t skill_id, PaidGrenadeFunction take);
// Takes the throw's ticket. Nullopt for a grenade that pays its own cost
[[nodiscard]] std::optional<AttackReach> TakePaidGrenade(
    user::User& user, int32_t skill_id,
    std::chrono::steady_clock::time_point now);

// CAddAttackAfterSkill::ResetAddSkill 0x4A6CF0, CP 458: the parent cools down
void ResetAddAttack(user::User& user, int32_t skill_id,
                    std::chrono::steady_clock::time_point now);

}  // namespace lonems::game::combat

#endif  // LONEMS_GAME_COMBAT_ADD_ATTACK_H_
