#include <algorithm>
#include <cstdint>

#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/damage_branch.h"
#include "game/job/job.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

using job::Job;
using job::JobId;
using skill::SkillId;
using Cts = stat::CharacterTemporaryStat;

namespace {

// dbl_1AC7C30, the percent divisor of every rate the branches apply
constexpr double kPercent = 100.0;

// dbl_1AC7890, which rounds the distance rates
constexpr double kRoundHalf = 0.5;

bool IsCrossbowJob(const int32_t job) {
  return job == JobId(Job::kCrossbowman) || job == JobId(Job::kSniper) ||
         job == JobId(Job::kCrossbowMaster);
}

// (int)(value * distance / range + 0.5), the distance rates of the Marksman
int32_t DistanceRate(const int32_t value, const int32_t distance,
                     const int32_t range) {
  return util::TruncateToInt32(
      static_cast<double>(util::MulWrapped(value, distance)) /
          static_cast<double>(range) +
      kRoundHalf);
}

}  // namespace

// Rangefinder: damage past x, critical rate inside it
LONEMS_DAMAGE_BRANCH_JOB(DamageBranchStep::kPCriticalPassive, 0xD2FEDF,
                         JobScope::Predicate(&IsCrossbowJob)) {
  const int32_t distance = context.attack_distance;
  if (distance < 0) {
    return;
  }
  const LearnedSkill rangefinder =
      context.Skill(SkillId::kCrossbowmanRangefinder);
  if (!rangefinder.learned()) {
    return;
  }
  const wz::SkillLevelData data = rangefinder.data();
  int32_t max_rate = data.z();
  int32_t max_damage = data.y();
  const LearnedSkill surplus =
      context.Skill(SkillId::kCrossbowMasterBoltSurplus);
  if (surplus.learned()) {
    max_rate = surplus.data().cr();
    max_damage = surplus.data().dam_r();
  }
  if (data.x() < distance) {
    context.distance_damage_r =
        std::min(DistanceRate(data.dam_r(), distance - data.x(), data.range()),
                 max_damage);
  } else {
    const int32_t rate =
        std::min({DistanceRate(data.cr(), data.x() - distance, data.range()),
                  max_rate, 100});
    context.critical_rate = util::AddWrapped(context.critical_rate, rate);
  }
}

// Vital Hunter: more ignored defense the farther the mob
LONEMS_DAMAGE_BRANCH_JOB(DamageBranchStep::kPCriticalPassive, 0xD300B4,
                         JobScope::Predicate(&IsCrossbowJob)) {
  const int32_t distance = context.attack_distance;
  if (distance < 0) {
    return;
  }
  const LearnedSkill hunter =
      context.Skill(SkillId::kCrossbowMasterVitalHunter);
  if (!hunter.learned()) {
    return;
  }
  const wz::SkillLevelData data = hunter.data();
  const int32_t ignore = util::AddWrapped(
      data.x(), DistanceRate(distance, data.ignore_mobpdp_r(), data.range()));
  context.ignore_defense_a12 = static_cast<double>(std::min(ignore, data.y()));
}

LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPCriticalSetup, 0xD3039E) {
  if (context.TemporaryReason(Cts::kExtremeArchery) ==
      skill::SkillIdValue(SkillId::kSniperRecklessHuntCrossbow)) {
    context.critical_max = util::AddWrapped(
        context.critical_max,
        std::clamp(context.TemporaryValue(Cts::kExtremeArchery), 0, 100));
  }
}

// sub_D07D90: a nonzero indie entry of Evasion Boost makes every line critical
LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPLineCount, 0xD30963) {
  if (context.user.temporary_stats == nullptr) {
    return;
  }
  for (const stat::TemporaryStatEntry& entry :
       context.user.temporary_stats->entries()) {
    if (stat::IsIndieTempStat(entry.stat) &&
        entry.reason == skill::SkillIdValue(SkillId::kRangerEvasionBoost) &&
        entry.value != 0) {
      context.next_attack_critical = true;
      return;
    }
  }
}

// Armor Break under a controlled mob, with level 1 data when unlearned
LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPBeforeDefense, 0xD31FEA) {
  if (context.defense <= 0.0 || context.user.temporary_stats == nullptr ||
      context.user.temporary_stats->GetExtra(Cts::kArmorPiercing, 0) == 0) {
    return;
  }
  const wz::SkillLevelData data =
      context.SkillData(SkillId::kBowMasterArmorBreak);
  context.defense = static_cast<double>(data.z()) / kPercent * context.defense;
  context.damage = context.damage / kPercent *
                       static_cast<double>(context.mob.pdr) *
                       static_cast<double>(data.x()) / kPercent +
                   context.damage;
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamageChain, 0xD32490,
                           SkillId::kBowMasterHurricane1020) {
  const LearnedSkill split =
      context.Skill(SkillId::kBowMasterHurricaneSplitAttack);
  if (split.learned()) {
    context.skill_damage = util::TruncateToInt32(
        static_cast<double>(split.data().x()) *
        static_cast<double>(context.skill_damage) / kPercent);
  }
}

// The Rangefinder damage P4 computed
LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPBeforeInstantDeath, 0xD3307D) {
  if (context.distance_damage_r > 0) {
    context.damage =
        context.damage + static_cast<double>(context.distance_damage_r) *
                             context.damage / kPercent;
  }
}

LONEMS_DAMAGE_BRANCH_JOB(DamageBranchStep::kPBeforeInstantDeath, 0xD3310B,
                         JobScope::Predicate(&IsCrossbowJob)) {
  if (!context.attack.alone) {
    return;
  }
  const LearnedSkill last_man =
      context.Skill(SkillId::kCrossbowMasterLastManStanding);
  if (last_man.learned()) {
    context.damage =
        context.damage + static_cast<double>(last_man.data().dam_r()) *
                             context.damage / kPercent;
  }
}

}  // namespace lonems::game::combat
