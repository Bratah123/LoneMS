#ifndef LONEMS_GAME_SKILL_RESISTANCE_BATTLE_MAGE_BATTLE_MAGE_H_
#define LONEMS_GAME_SKILL_RESISTANCE_BATTLE_MAGE_BATTLE_MAGE_H_

#include <cstddef>
#include <cstdint>

#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::combat {
struct AttackResult;
}  // namespace lonems::game::combat

namespace lonems::game::skill {

// DecodeForLocal 0x469178 block u32 -> SS+0x3510, no reader: the caster id
inline constexpr size_t kBMageAuraCasterIdExtra = 0;
// DecodeForLocal 0x469178 block u8 -> SS+0x351C, no reader: 1 on the caster
inline constexpr size_t kBMageAuraModeExtra = 1;
inline constexpr int32_t kBMageAuraCaster = 1;
inline constexpr int32_t kBMageAuraMember = 0;

// DoActiveSkill_Aura 0x1547C50: ends the caster's other aura, sets this one
void CastBMageAura(user::User& user, const wz::SkillEntry& skill,
                   int32_t level);
// Marks each live mob the attack damaged for a learner of 32111016
void SetDarknessEmblem(const user::User& user,
                       const combat::AttackResult& result, int32_t reason);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_RESISTANCE_BATTLE_MAGE_BATTLE_MAGE_H_
