#ifndef LONEMS_GAME_SKILL_EXPLORER_WARRIOR_PAGE_H_
#define LONEMS_GAME_SKILL_EXPLORER_WARRIOR_PAGE_H_

#include <cstdint>

#include "game/combat/combat.h"
#include "game/stat/temporary_stat.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// MobStat Stun and Seal n, which CMob only tests for nonzero
inline constexpr int32_t kMobStatusActive = 1;

// is_weapon_charge_skill 0xC696C0: Flame, Blizzard, Lightning, Divine
[[nodiscard]] bool IsWeaponChargeSkill(int32_t skill_id);
// mElementalCharge, 0 without the stat
[[nodiscard]] int32_t GetElementalCharges(
    const stat::TemporaryStats& temporary);
// z of 1220010 when learned, else of 1200014
[[nodiscard]] int32_t GetMaxElementalCharges(const user::User& user);
// Ends ElementalCharge with LP 46 and forgets the last charge skill
void ResetElementalCharge(user::User& user);
// The charge's own status on each live target, then Advanced Charge's kill
void ApplyChargeStatuses(user::User& user, const combat::AttackRequest& request,
                         const wz::SkillLevelData& data,
                         const combat::AttackResult& result);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_WARRIOR_PAGE_H_
