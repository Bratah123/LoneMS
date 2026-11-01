#ifndef LONEMS_GAME_SKILL_EXPLORER_ARCHER_H_
#define LONEMS_GAME_SKILL_EXPLORER_ARCHER_H_

#include <cstdint>
#include <span>

#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "game/stat/temporary_stat.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// MobStat Stun and Freeze n, which CMob only tests for nonzero
inline constexpr int32_t kArrowMobStatusActive = 1;
// A prop every roll passes
inline constexpr int32_t kArrowPropAlways = 100;

[[nodiscard]] bool RollArrowProp(const field::Field& field, int32_t prop);

// Every live target the attack damaged gets the stats on a prop roll
void SetHitMobStatus(const user::User& user, const combat::AttackResult& result,
                     std::span<const mob::MobTemporaryStatEntry> stats,
                     int32_t prop, bool bosses);

struct ArrowBurn {
  int32_t skill_id = 0;
  int32_t lines = 1;
  int32_t dot = 0;
  int32_t interval_seconds = 1;
  int32_t time_seconds = 0;
  int32_t max_super_pos = 0;
};
// dot percent of each live damaged target's mean line, every interval
void BurnHitMobs(const user::User& user, const combat::AttackResult& result,
                 const ArrowBurn& burn);

// Mortal Blow kills a normal target left below x percent HP on a y roll
void TryMortalBlow(user::User& user, const wz::SkillLevelData& data,
                   int32_t skill_id, const combat::AttackResult& result);

// True when the cast found its own entries set and ended them instead
[[nodiscard]] bool ToggleOffBuff(user::User& user, int32_t skill_id);
// A stat a recast or a reset ends gets the toggle term, never term 0
void HoldUntilToggledOff(stat::TemporaryStatEntry& entry,
                         stat::TemporaryStatClock::time_point now);
// ExtremeArchery until cancelled, IndieDamR beside it when above 0
void ApplyRecklessHunt(user::User& user, const wz::SkillEntry& skill,
                       int32_t level, int32_t value, int32_t rate,
                       int32_t indie_dam_r);

void ApplyArrowBooster(user::User& user, const wz::SkillEntry& skill,
                       int32_t level);
void ApplySoulArrow(user::User& user, const wz::SkillEntry& skill,
                    int32_t level);
void ApplySharpEyes(user::User& user, const wz::SkillEntry& skill,
                    int32_t level, SkillId persist, SkillId guardbreak,
                    SkillId critical_chance);
void ApplyIllusionStep(user::User& user, const wz::SkillEntry& skill,
                       int32_t level);
// LP 642 after a mob hit the client evaded, which opens its micro buff
void SendDodgeSkillReadyOnEvasion(user::User& user, int32_t skill_id,
                                  const SkillEventData::MobHitMissed& missed);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_ARCHER_H_
