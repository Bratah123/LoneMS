#ifndef LONEMS_GAME_SKILL_EXPLORER_ROGUE_ROGUE_H_
#define LONEMS_GAME_SKILL_EXPLORER_ROGUE_ROGUE_H_

#include <cstdint>

#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// DarkSight n is x, which the client only tests for nonzero
void ApplyDarkSight(user::User& user, const wz::SkillEntry& skill,
                    int32_t level);
// Speed and Jump, which UserSkills::ApplyPartySkill copies to those in range
void ApplyHaste(user::User& user, const wz::SkillEntry& skill, int32_t level);

// ShadowPartner n is x, which the shoot only tests for nonzero
void ApplyShadowPartner(user::User& user, const wz::SkillEntry& skill,
                        int32_t level);

// Venom, or its upgrade once learned: a burn on prop per live damaged target
void ApplyVenom(user::User& user, const wz::SkillEntry& skill, int32_t level,
                SkillId upgrade, const SkillEventData::AttackResolved& attack);
// The upgrade's burn, which stacks up to its dotSuperpos
void ApplyToxicVenom(const user::User& user, const wz::SkillEntry& skill,
                     int32_t level,
                     const SkillEventData::AttackResolved& attack);

// Shadow Meld's IndiePAD, at most once per kShadowMeldCooldown. True if set
bool TriggerShadowMeld(user::User& user, const wz::SkillEntry& skill,
                       int32_t level);

// x percent of an ally's hit back at the mob, at most half its max HP
void ReflectAllyHit(user::User& owner, const wz::SkillLevelData& data,
                    const SkillEventData::SummonedAllyHit& hit);

[[nodiscard]] bool DamagedLiveTarget(const combat::AttackResult& result);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_ROGUE_ROGUE_H_
