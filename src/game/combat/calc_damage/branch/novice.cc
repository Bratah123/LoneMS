#include <cstdint>

#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/damage_branch.h"
#include "game/job/job.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "util/numeric.h"

namespace lonems::game::combat {

using skill::SkillId;

namespace {

// The skill roots 0xD30C37 leaves out of the novice id % 10000 test
constexpr int32_t kCommonSkillRoot = 8000;
constexpr int32_t kCommon2SkillRoot = 8001;

int32_t NoviceSkillId(const int32_t job, const SkillId novice_skill) {
  return util::AddWrapped(
      util::MulWrapped(skill::GetNoviceSkillRoot(job), skill::kSkillsPerRoot),
      skill::SkillIdValue(novice_skill));
}

}  // namespace

// Bamboo Rain on every beginner root
LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPLineBegin, 0xD30C76) {
  // dbl_1AEC288, the share of a boss's max HP Bamboo Rain deals
  constexpr double kBossHpRate = 0.3;
  const int32_t id = context.skill.skill_id;
  const int32_t root = id / skill::kSkillsPerRoot;
  if (root == kCommonSkillRoot || root == kCommon2SkillRoot ||
      !job::IsBeginnerJob(root) ||
      id % skill::kSkillsPerRoot !=
          skill::SkillIdValue(SkillId::kNoviceBambooRain)) {
    return;
  }
  const int32_t max_hp = context.mob.max_hp;
  const int32_t damage =
      context.mob.boss
          ? util::TruncateToInt32(static_cast<double>(max_hp) * kBossHpRate)
          : max_hp;
  context.EndLine(util::TruncateToInt32(
      GetStarForceDamageRate(context.attack.star_force_class) *
      static_cast<double>(damage)));
}

LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPLineBegin, 0xD30D22) {
  if (skill::GetNoviceSkillFromRace(context.skill.skill_id) ==
      skill::SkillIdValue(SkillId::kNoviceRageOfPharaoh)) {
    context.EndLine(context.MobMaxHpDamage());
  }
}

// The Visitor attacks of the attacker's own beginner root deal fixdamage
LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPAfterHit, 0xD314A9) {
  if (!context.skill.data.valid()) {
    return;
  }
  const int32_t id = context.skill.skill_id;
  const int32_t job = context.user.job;
  if (id == NoviceSkillId(job, SkillId::kNoviceVisitorMeleeAttack) ||
      id == NoviceSkillId(job, SkillId::kNoviceVisitorRangeAttack) ||
      id == skill::SkillIdValue(SkillId::kUnknownCommonSkill1209)) {
    context.EndLine(context.skill.data.fix_damage());
  }
}

// The Weakness skills compare their mobCode with dwMobID, the object id
LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPAfterCritical, 0xD32D3E) {
  constexpr double kPercent = 100.0;
  for (const SkillId weakness :
       {SkillId::kNovicePigWeakness, SkillId::kNoviceStumpWeakness,
        SkillId::kNoviceSlimeWeakness}) {
    const LearnedSkill learned = context.Skill(
        static_cast<SkillId>(NoviceSkillId(context.user.job, weakness)));
    if (learned.learned() && context.mob.mob_id == learned.entry->mob_code()) {
      context.damage = static_cast<double>(learned.data().damage()) / kPercent *
                       context.damage;
    }
  }
}

}  // namespace lonems::game::combat
