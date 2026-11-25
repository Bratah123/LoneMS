#ifndef LONEMS_GAME_SKILL_EXPLORER_EXPLORER_H_
#define LONEMS_GAME_SKILL_EXPLORER_EXPLORER_H_

#include <chrono>
#include <cstdint>
#include <span>

#include "game/combat/combat.h"
#include "game/mob/mob.h"
#include "game/stat/temporary_stat.h"
#include "wz/skill_info.h"

namespace lonems::game::field {
class Field;
}  // namespace lonems::game::field

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// MobStat Stun, Freeze and Web n, which CMob only tests for nonzero
inline constexpr int32_t kSkillMobStatusActive = 1;
// A prop every roll passes
inline constexpr int32_t kSkillPropAlways = 100;

[[nodiscard]] bool RollSkillProp(const field::Field& field, int32_t prop);

struct MobStatusRoll {
  int32_t prop = 0;
  int32_t seconds = 0;
  int32_t boss_prop = 0;
  int32_t boss_seconds = 0;
};

void SetHitMobStatus(const user::User& user, const combat::AttackResult& result,
                     std::span<const mob::MobTemporaryStatEntry> stats,
                     const MobStatusRoll& roll);

// Every live target the attack damaged gets the stats on a prop roll
void SetHitMobStatus(const user::User& user, const combat::AttackResult& result,
                     std::span<const mob::MobTemporaryStatEntry> stats,
                     int32_t prop, bool bosses);

// One stat on each live damaged target, no guard on the duration or prop
void SetHitMobStat(const user::User& user, const combat::AttackResult& result,
                   mob::MobStatFlag flag, int32_t value, int32_t reason,
                   std::chrono::milliseconds duration, int32_t prop,
                   bool bosses);
// Stun on each live damaged normal target passing the prop roll
void StunHitMobs(const user::User& user, const combat::AttackResult& result,
                 int32_t reason, int32_t prop, int32_t seconds);

enum class HitDamage : uint8_t { kAny, kDamaged };

[[nodiscard]] const mob::Mob* FindLiveHitMob(const field::Field& field,
                                             uint32_t mob_id);

// Each target not killed whose mob is still alive. Rolls stay in visit
template <typename Visit>
void ForEachLiveHitMob(const field::Field& field,
                       const combat::AttackResult& result,
                       const HitDamage damage, const Visit& visit) {
  for (const combat::AttackTargetResult& target : result.target_list()) {
    if (target.killed ||
        (damage == HitDamage::kDamaged && target.damage <= 0)) {
      continue;
    }
    const mob::Mob* mob = FindLiveHitMob(field, target.mob_id);
    if (mob == nullptr) {
      continue;
    }
    visit(target, *mob);
  }
}

struct SkillBurn {
  int32_t skill_id = 0;
  int32_t lines = 1;
  int32_t dot = 0;
  int32_t interval_seconds = 1;
  int32_t time_seconds = 0;
  int32_t max_super_pos = 0;
  bool keep_one_hp = false;
};
// dot percent of each live damaged target's mean line, every interval
void BurnHitMobs(const user::User& user, const combat::AttackResult& result,
                 const SkillBurn& burn);
// Each live damaged target passing the prop roll: the burn, then the stats
void BurnHitMobsOnProp(const user::User& user,
                       const combat::AttackResult& result,
                       const SkillBurn& burn,
                       std::span<const mob::MobTemporaryStatEntry> stats,
                       int32_t prop, bool stats_on_bosses);

// Booster n is the skill's x, the attack speed steps it adds
void ApplyWeaponBooster(user::User& user, const wz::SkillEntry& skill,
                        int32_t level);

// BasicStatUp n is the percent BasicStat::SetFrom adds to each base stat
void ApplyMapleWarrior(user::User& user, const wz::SkillEntry& skill,
                       int32_t level);
// IndieDamR and IndieMaxDamageOver, the damage cap CalcDamage adds
void ApplyEpicAdventure(user::User& user, const wz::SkillEntry& skill,
                        int32_t level);
// Ends every disease a mob skill put on the user
void CureMobDiseases(user::User& user);

// The damage an accepted attack dealt its targets
[[nodiscard]] int64_t SumAttackDamage(const combat::AttackResult& result);
// A PowerTransferGauge pool of n HP, kept on the caster with gauge's term
void FillPowerTransferGauge(user::User& user,
                            const stat::TemporaryStatEntry& gauge,
                            int64_t pool);
// SetDamaged 0x150D0B4 takes its share but never lowers n, the server does
void DrainPowerTransferGauge(user::User& user, int32_t skill_id,
                             int32_t absorbed);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_EXPLORER_H_
