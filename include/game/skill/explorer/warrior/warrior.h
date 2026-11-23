#ifndef LONEMS_GAME_SKILL_EXPLORER_WARRIOR_WARRIOR_H_
#define LONEMS_GAME_SKILL_EXPLORER_WARRIOR_WARRIOR_H_

#include <chrono>
#include <cstddef>
#include <cstdint>

#include "game/mob/mob_stat_flag.h"
#include "wz/skill_info.h"

namespace lonems::game::mob {
class Mob;
struct BurnedInfo;
}  // namespace lonems::game::mob

namespace lonems::game::combat {
struct AttackResult;
struct AttackTargetResult;
}  // namespace lonems::game::combat

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// NotDamaged n, which DecodeForLocal reads as a u16 and the client tests != 0
inline constexpr int32_t kNotDamagedActive = 1;

// Self Recovery's text, 1110000 and 51110000: hp and mp every 4 seconds
inline constexpr std::chrono::milliseconds kSelfRecoveryInterval{4000};
inline constexpr size_t kSelfRecoveryReadyValue = 0;

// The buffs Magic Crash and Smite Shield end on a mob
[[nodiscard]] mob::MobStatFlags GetMobBuffStats(const mob::Mob& mob);

void ApplySmite(const user::User& user, const combat::AttackResult& result,
                int32_t skill_id, const wz::SkillLevelData& skill);

// dot percent of the target's mean line every dotInterval seconds
[[nodiscard]] mob::BurnedInfo MakeDotBurn(
    const user::User& user, const wz::SkillLevelData& data, int32_t skill_id,
    const combat::AttackTargetResult& target,
    std::chrono::steady_clock::time_point now);

void TickSelfRecovery(user::User& user, const wz::SkillEntry& skill,
                      int32_t level);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_WARRIOR_WARRIOR_H_
