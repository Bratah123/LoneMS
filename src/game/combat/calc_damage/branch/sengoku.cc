#include <cstdint>
#include <utility>

#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/damage_branch.h"
#include "game/item/body_part.h"
#include "game/job/job.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"

namespace lonems::game::combat {

using job::Job;
using job::JobId;
using skill::SkillId;
using stat::CharacterTemporaryStat;

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPAfterDarkness, 0xD31121,
                           SkillId::kHayato4HitokiriStrike,
                           SkillId::kCommon2HitokiriStrike) {
  if (context.mob.boss || context.line != 0) {
    return;
  }
  const double roll = context.Roll(0.0, 100.0);
  if (roll < static_cast<double>(context.skill.data.y())) {
    context.critical_rate = 100;
    context.EndLine(context.mob.max_hp);
  }
}

namespace {

bool IsHayatoScope(const int32_t job) {
  return job::IsJobBranch(job, Job::kHayato) || job == JobId(Job::kHayatoJr);
}

bool IsKannaScope(const int32_t job) {
  return job::IsJobBranch(job, Job::kKanna) || job == JobId(Job::kKannaJr);
}

}  // namespace

// CalcDamage_ApplyShimadaHeart 0xD2ADA0: Shimada Heart scales by the total PDD
LONEMS_DAMAGE_BRANCH_JOB(DamageBranchStep::kPBeforeCritical, 0xD328FB,
                         JobScope::Predicate(&IsHayatoScope)) {
  const int32_t job = context.user.job;
  if (!job::IsJobBranch(job, Job::kHayato) && job != JobId(Job::kHayatoJr)) {
    return;
  }
  const LearnedSkill heart = context.Skill(SkillId::kHayatoJrShimadaHeart);
  if (heart.level <= 0) {
    return;
  }
  const double pdd = static_cast<double>(context.user.total_pdd);
  const double per = static_cast<double>(
      DamageBranchContext::LevelData(heart.entry, heart.level).x());
  context.damage = pdd / per * context.damage / 100.0 + context.damage;
}

// CalcDamage_GetKannaFanDamR 0xD05200, the Kasen damage rate with a fan
LONEMS_DAMAGE_BRANCH_JOB(DamageBranchStep::kPDamageRate, 0xD33688,
                         JobScope::Predicate(&IsKannaScope)) {
  const int32_t job = context.user.job;
  if (context.attack.weapon_type !=
          std::to_underlying(item::WeaponType::kFan) ||
      (!job::IsJobBranch(job, Job::kKanna) && job != JobId(Job::kKannaJr))) {
    return;
  }
  const LearnedSkill kasen = context.Skill(SkillId::kKanna4Kasen);
  if (kasen.level != 0 && kasen.entry != nullptr) {
    context.damage_rate +=
        DamageBranchContext::LevelData(kasen.entry, kasen.level).dam_r();
  }
}

// IsRemoteRush 0xD028C0, whose 80011067 is registered with the explorer ids
LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPDamageRateBonus, 0xD33B90,
                           SkillId::kUnknownKannaJrSkill1185,
                           SkillId::kUnknownKannaSkill1006) {
  const int32_t mark =
      context.TemporaryValue(CharacterTemporaryStat::kShikigamiHaunting);
  if (mark != 0) {
    context.damage_rate += mark;
  }
}

}  // namespace lonems::game::combat
