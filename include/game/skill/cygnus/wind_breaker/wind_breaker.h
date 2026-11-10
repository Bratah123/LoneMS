#ifndef LONEMS_GAME_SKILL_CYGNUS_WIND_BREAKER_WIND_BREAKER_H_
#define LONEMS_GAME_SKILL_CYGNUS_WIND_BREAKER_WIND_BREAKER_H_

#include <array>
#include <cstdint>
#include <span>

#include "game/mob/mob_stat_flag.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

struct TriflingWindTier {
  // is_forceatom_attack_skill 0xC707A0 lists the passive, its normal atom
  SkillId passive;
  SkillId enhanced_atom;
};
// The highest tier first, and only the highest learned one starts atoms
inline constexpr std::array<TriflingWindTier, 3> kTriflingWindTiers = {{
    {.passive = SkillId::kWindBreaker4TriflingWindIii3,
     .enhanced_atom = SkillId::kWindBreaker4TriflingWindIii10},
    {.passive = SkillId::kWindBreaker3TriflingWindIi22,
     .enhanced_atom = SkillId::kWindBreaker3TriflingWindIi27},
    {.passive = SkillId::kWindBreaker2TriflingWindI22,
     .enhanced_atom = SkillId::kWindBreaker2TriflingWindI27},
}};

// An atom or a splash would chain, and Sentient Arrow's text rules it out
inline constexpr auto kNoAtomSkills = std::to_array<SkillId>({
    SkillId::kWindBreaker2TriflingWindI22,
    SkillId::kWindBreaker2TriflingWindI27,
    SkillId::kWindBreaker3TriflingWindIi22,
    SkillId::kWindBreaker3TriflingWindIi27,
    SkillId::kWindBreaker4TriflingWindIii3,
    SkillId::kWindBreaker4TriflingWindIii10,
    SkillId::kWindBreaker4StormBringer,
    SkillId::kWindBreaker3SentientArrow,
    SkillId::kWindBreaker4SpiralingVortex1009,
});

struct EmeraldAuraStat {
  mob::MobStatFlag stat;
  int32_t (wz::SkillLevelData::*value)() const;
  bool bosses;
};
// Its text: "Enemies intoxicated by the scent will slow down"
inline constexpr std::array kEmeraldFlowerAura = {
    EmeraldAuraStat{.stat = mob::MobStatFlag::kSpeed,
                    .value = &wz::SkillLevelData::z,
                    .bosses = false},
};
// Its text adds Monster DEF w and Damage Intake y
inline constexpr std::array kEmeraldDustAura = {
    EmeraldAuraStat{.stat = mob::MobStatFlag::kSpeed,
                    .value = &wz::SkillLevelData::z,
                    .bosses = false},
    EmeraldAuraStat{.stat = mob::MobStatFlag::kPDR,
                    .value = &wz::SkillLevelData::w,
                    .bosses = true},
    EmeraldAuraStat{.stat = mob::MobStatFlag::kAddDamSkill2,
                    .value = &wz::SkillLevelData::y,
                    .bosses = true},
};

// LP 411 type 7 at random mobs in the tier's rect, a permit per atom
void IssueTriflingWindAtoms(user::User& user, const wz::SkillEntry& tier,
                            int32_t level,
                            const SkillEventData::AttackResolved& attack);
// LP 411 type 8 at each damaged mob that passes the buff's prop roll
void IssueStormBringerAtoms(user::User& user, const wz::SkillEntry& skill,
                            int32_t level,
                            const SkillEventData::AttackResolved& attack);
// Ends the other Albatross, then Albatross n and the indie stats of this one
void ApplyAlbatross(user::User& user, const wz::SkillEntry& skill,
                    int32_t level);
// A flower's field tick: the stats on the live mobs in each one's rect
void TickEmeraldAura(user::User& user, const wz::SkillEntry& skill,
                     int32_t level, std::span<const EmeraldAuraStat> stats);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_CYGNUS_WIND_BREAKER_WIND_BREAKER_H_
