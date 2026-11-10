#ifndef LONEMS_GAME_SKILL_CYGNUS_STRIKER_STRIKER_H_
#define LONEMS_GAME_SKILL_CYGNUS_STRIKER_STRIKER_H_

#include <array>
#include <cstddef>
#include <cstdint>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/skill/skill_id.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// Their texts: each adds its prop to the Lightning buff chance, v to its cap
inline constexpr std::array kLightningStackSkills = {
    SkillId::kStrikerLightningElemental, SkillId::kStrikerElectrified,
    SkillId::kStriker2LightningBoost,    SkillId::kStriker3LightningLord,
    SkillId::kStriker4ThunderGod,
};
// Their texts: this skill does not activate the Lightning buff
inline constexpr std::array kNoLightningStackSkills = {
    SkillId::kStriker3Gale,
    SkillId::kStriker4Typhoon,
    SkillId::kStriker4Annihilate,
};
// Primal Bolt's text: it removes the cooldown of Gale, which Typhoon upgrades
inline constexpr std::array kLightningSpendSkills = {
    SkillId::kStriker3Gale,
    SkillId::kStriker4Typhoon,
};

// DecodeForLocal 0x469465 u32 -> SS+7956 mIgnoreTargetDEF, the stack count
inline constexpr size_t kLightningStackCountExtra = 0;

// StrikerHyperElectric is set, which TryDoingMeleeAttack 0x14DF3CB tests
[[nodiscard]] bool IsPrimalBoltActive(const user::User& user);
// The count of the IgnoreTargetDEF entry Lightning Elemental owns, 0 for none
[[nodiscard]] int32_t GetLightningStacks(const user::User& user);
// The sum of v over the learned stack skills
[[nodiscard]] int32_t GetLightningStackCap(const user::User& user);
// The sum of prop over the learned stack skills
[[nodiscard]] int32_t GetLightningStackProp(const user::User& user);
// The stack at this count with a new timer, 0 or less sets nothing
void SetLightningStacks(user::User& user, int32_t stacks);
// The held stack with its ignore DEF computed again, on the timer it has
void ResendLightningStacks(user::User& user);
// Ends the stack alone and returns the count it held
int32_t SpendLightningStacks(user::User& user);

// TryDoingMeleeAttack 0x14DF3AD: x stacks, or StrikerHyperElectric
[[nodiscard]] combat::AttackGate CheckLightningSpendGate(
    const user::User& user, const wz::SkillLevelData& skill);
// Primal Bolt's text removes the cooldown, which only LP 745 gives the client
[[nodiscard]] int32_t GetLightningSpendCooltime(const user::User& user,
                                                const wz::SkillEntry& skill,
                                                int32_t level);
// Their texts: the stacks become y damage percent each for time seconds
void SpendLightningStacksIntoDamage(user::User& user,
                                    const combat::AttackRequest& request,
                                    const wz::SkillLevelData& skill);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_CYGNUS_STRIKER_STRIKER_H_
