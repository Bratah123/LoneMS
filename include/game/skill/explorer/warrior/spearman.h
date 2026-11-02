#ifndef LONEMS_GAME_SKILL_EXPLORER_WARRIOR_SPEARMAN_H_
#define LONEMS_GAME_SKILL_EXPLORER_WARRIOR_SPEARMAN_H_

#include <chrono>
#include <cstdint>

#include "game/combat/combat.h"
#include "game/stat/temporary_stat.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// sBeholder SecondaryStat+0x1674 -> CSummoned::ChangeType 0xD63520 mode
inline constexpr size_t kBeholderModeExtra = 0;
// ssBeholder SecondaryStat+0x1680, 1311014 -> TryDoingHeal 0xD5CE60 shock
inline constexpr size_t kBeholderShockExtra = 1;

// The Evil Eye's Beholder entry, nullptr while the user has none
[[nodiscard]] const stat::TemporaryStatEntry* FindBeholder(
    const stat::TemporaryStats& temporary);
// TryDoingHeal 0xD5CEED: 1311014 for an Evil Eye under ssBeholder, else 0
[[nodiscard]] int32_t GetEvilEyeShockSkill(
    int32_t summoned_skill_id, const stat::TemporaryStats& temporary);
// Sends Beholder again with new extras and the same expiry. False without one
bool UpdateBeholder(user::User& user, int32_t mode_skill_id,
                    int32_t shock_skill_id);

// Stuns each live non-boss target with a prop percent chance, LP 768
void StunAttackTargets(user::User& user, const combat::AttackResult& result,
                       int32_t skill_id, int32_t prop,
                       std::chrono::milliseconds duration);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_WARRIOR_SPEARMAN_H_
