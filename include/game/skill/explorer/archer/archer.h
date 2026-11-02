#ifndef LONEMS_GAME_SKILL_EXPLORER_ARCHER_ARCHER_H_
#define LONEMS_GAME_SKILL_EXPLORER_ARCHER_ARCHER_H_

#include <cstdint>

#include "game/combat/combat.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "game/stat/temporary_stat.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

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

#endif  // LONEMS_GAME_SKILL_EXPLORER_ARCHER_ARCHER_H_
