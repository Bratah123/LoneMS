#ifndef LONEMS_GAME_SKILL_SENGOKU_HAYATO_HAYATO_H_
#define LONEMS_GAME_SKILL_SENGOKU_HAYATO_HAYATO_H_

#include <cstddef>
#include <cstdint>

#include "game/skill/skill_event.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::wz {
class SkillEntry;
}  // namespace lonems::wz

namespace lonems::game::skill {

// DecodeForLocal 0x469067 reads 390's extra u32 -> SecondaryStat+0x3690
inline constexpr size_t kStanceAutoAttackExtra = 0;
// CheckMissByAddEvasionSkill 0x1498630 sends an evaded hit as this damage
inline constexpr int32_t kEvadedHitDamage = -1;

// get_powerguard_skill_id 0xCDA220: job 4001 and every 41xx job
[[nodiscard]] bool IsHayatoJob(int32_t job);
// CTS 390 is held, by 41001001 or 40011186
[[nodiscard]] bool HasStance(const user::User& user);
// The reason CTS 390 is held by, 0 when none
[[nodiscard]] int32_t GetStanceSkill(const user::User& user);
// The repeat skill 390's extra names for a cast of stance_skill, 0 for none
[[nodiscard]] int32_t GetStanceAutoAttackSkill(const user::User& user,
                                               int32_t stance_skill);
// 390, 397, IndieCr and 391 under one reason, held until it is ended
void ApplyBattoujutsuStance(user::User& user, const wz::SkillEntry& skill,
                            int32_t level);
// A Hayato attack's damaged targets bleed on the skill's prop roll
void BleedHitMobs(const user::User& user, const wz::SkillEntry& skill,
                  int32_t level, const SkillEventData::AttackResolved& attack);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_SENGOKU_HAYATO_HAYATO_H_
