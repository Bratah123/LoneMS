#include "game/skill/explorer/explorer.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_skill.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

const mob::Mob* FindLiveHitMob(const field::Field& field,
                               const uint32_t mob_id) {
  const mob::Mob* mob = field.mob_pool().Find(mob_id);
  return mob != nullptr && !mob->dead() ? mob : nullptr;
}

bool RollSkillProp(const field::Field& field, const int32_t prop) {
  return field.rng() != nullptr &&
         field.rng()->NextInt(0, util::kPercent32 - 1) < prop;
}

void SetHitMobStatus(const user::User& user, const combat::AttackResult& result,
                     const std::span<const mob::MobTemporaryStatEntry> stats,
                     const int32_t prop, const bool bosses) {
  field::Field* field = user.field();
  if (field == nullptr || stats.empty()) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead() ||
        (!bosses && mob->IsBossMob()) || !RollSkillProp(*field, prop)) {
      continue;
    }
    std::ignore = field->SetMobTemporaryStat(target.mob_id, stats, now);
  }
}

void SetHitMobStat(const user::User& user, const combat::AttackResult& result,
                   const mob::MobStatFlag flag, const int32_t value,
                   const int32_t reason,
                   const std::chrono::milliseconds duration, const int32_t prop,
                   const bool bosses) {
  const mob::MobTemporaryStatEntry status{
      .stat = flag,
      .value = value,
      .reason = reason,
      .expire = field::FieldClock::now() + duration};
  SetHitMobStatus(user, result, std::span(&status, 1), prop, bosses);
}

void StunHitMobs(const user::User& user, const combat::AttackResult& result,
                 const int32_t reason, const int32_t prop,
                 const int32_t seconds) {
  SetHitMobStat(user, result, mob::MobStatFlag::kStun, kSkillMobStatusActive,
                reason, std::chrono::seconds(seconds), prop, false);
}

void SetHitMobStatus(const user::User& user, const combat::AttackResult& result,
                     const std::span<const mob::MobTemporaryStatEntry> stats,
                     const MobStatusRoll& roll) {
  field::Field* field = user.field();
  if (field == nullptr || stats.empty() ||
      stats.size() > mob::kMaxMobTemporaryStats) {
    return;
  }
  std::array<mob::MobTemporaryStatEntry, mob::kMaxMobTemporaryStats> entries;
  std::ranges::copy(stats, entries.begin());
  const field::FieldClock::time_point now = field::FieldClock::now();
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead()) {
      continue;
    }
    const bool boss = mob->IsBossMob();
    const int32_t seconds = boss ? roll.boss_seconds : roll.seconds;
    if (seconds <= 0 ||
        !RollSkillProp(*field, boss ? roll.boss_prop : roll.prop)) {
      continue;
    }
    const auto applied = std::span(entries).first(stats.size());
    for (mob::MobTemporaryStatEntry& entry : applied) {
      entry.expire = now + std::chrono::seconds(seconds);
    }
    std::ignore = field->SetMobTemporaryStat(target.mob_id, applied, now);
  }
}

void BurnHitMobs(const user::User& user, const combat::AttackResult& result,
                 const SkillBurn& burn) {
  field::Field* field = user.field();
  if (field == nullptr || burn.dot <= 0 || burn.time_seconds <= 0) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const int32_t interval =
      std::max(burn.interval_seconds, 1) * util::kMillisPerSecond32;
  const int32_t duration = burn.time_seconds * util::kMillisPerSecond32;
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead()) {
      continue;
    }
    const int64_t mean = target.damage / std::max(burn.lines, 1);
    std::ignore = field->SetMobBurned(
        target.mob_id,
        mob::BurnedInfo{.character_id = user.character_id(),
                        .skill_id = burn.skill_id,
                        .damage = util::ClampToInt32(std::max<int64_t>(
                            mean * burn.dot / util::kPercent32, 1)),
                        .interval = interval,
                        .end = now + std::chrono::milliseconds(duration),
                        .dot_animation = interval + duration,
                        .dot_count = duration / interval,
                        .super_pos = burn.max_super_pos > 0 ? 1 : 0,
                        .max_super_pos = burn.max_super_pos,
                        .keep_one_hp = burn.keep_one_hp},
        now);
  }
}

void BurnHitMobsOnProp(const user::User& user,
                       const combat::AttackResult& result,
                       const SkillBurn& burn,
                       const std::span<const mob::MobTemporaryStatEntry> stats,
                       const int32_t prop, const bool stats_on_bosses) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  combat::AttackResult rolled;
  for (const combat::AttackTargetResult& target : result.target_list()) {
    if (target.killed || target.damage <= 0 || !RollSkillProp(*field, prop)) {
      continue;
    }
    rolled.targets[rolled.target_count++] = target;
  }
  if (rolled.target_count == 0) {
    return;
  }
  BurnHitMobs(user, rolled, burn);
  SetHitMobStatus(user, rolled, stats, kSkillPropAlways, stats_on_bosses);
}

void ApplyWeaponBooster(user::User& user, const wz::SkillEntry& skill,
                        const int32_t level) {
  static constexpr std::array<SkillStat, 1> kRows = {{
      {stat::CharacterTemporaryStat::kBooster, wz::SkillField::kX},
  }};
  SetSkillStats(user, skill, level, kRows);
}

void ApplyMapleWarrior(user::User& user, const wz::SkillEntry& skill,
                       const int32_t level) {
  static constexpr std::array<SkillStat, 1> kRows = {{
      {stat::CharacterTemporaryStat::kBasicStatUp, wz::SkillField::kX},
  }};
  SetSkillStats(user, skill, level, kRows);
}

void ApplyEpicAdventure(user::User& user, const wz::SkillEntry& skill,
                        const int32_t level) {
  static constexpr std::array<SkillStat, 2> kRows = {{
      {stat::CharacterTemporaryStat::kIndieDamR, wz::SkillField::kIndieDamR},
      {stat::CharacterTemporaryStat::kIndieMaxDamageOver,
       wz::SkillField::kIndieMaxDamageOver},
  }};
  SetSkillStats(user, skill, level, kRows);
}

void CureMobDiseases(user::User& user) {
  while (true) {
    const auto entries = user.buffs().temporary_stats().entries();
    const auto disease = std::ranges::find_if(entries, mob::IsMobDiseaseEntry);
    if (disease == entries.end()) {
      return;
    }
    user.buffs().ResetTemporaryStat(disease->reason);
  }
}

int64_t SumAttackDamage(const combat::AttackResult& result) {
  int64_t damage = 0;
  for (const combat::AttackTargetResult& target : result.target_list()) {
    damage += std::max<int64_t>(0, target.damage);
  }
  return damage;
}

void FillPowerTransferGauge(user::User& user,
                            const stat::TemporaryStatEntry& gauge,
                            const int64_t pool) {
  stat::TemporaryStatEntry next = gauge;
  next.value = util::ClampToInt32(pool);
  next.caster_only = true;
  user.buffs().SetTemporaryStat(std::span(&next, 1));
}

void DrainPowerTransferGauge(user::User& user, const int32_t skill_id,
                             const int32_t absorbed) {
  const stat::TemporaryStats& temporary = user.buffs().temporary_stats();
  if (absorbed <= 0 ||
      temporary.GetReason(stat::CharacterTemporaryStat::kPowerTransferGauge) !=
          skill_id) {
    return;
  }
  const stat::TemporaryStatEntry* gauge =
      temporary.Get(stat::CharacterTemporaryStat::kPowerTransferGauge);
  if (gauge == nullptr || gauge->value <= absorbed) {
    user.buffs().ResetTemporaryStat(skill_id);
    return;
  }
  stat::TemporaryStatEntry next = *gauge;
  next.value -= absorbed;
  user.buffs().SetTemporaryStat(std::span(&next, 1));
}

}  // namespace lonems::game::skill
