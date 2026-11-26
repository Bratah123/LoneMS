#include <array>
#include <cstdint>

#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/combat/calc_damage/damage_branch.h"
#include "game/job/job.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

using job::Job;
using skill::SkillId;
using stat::CharacterTemporaryStat;

namespace {

// std::_Pow_int 0x4DA1D0, square and multiply
double PowInt(double base, const int32_t exponent) {
  auto remaining = static_cast<uint32_t>(exponent);
  if (exponent < 0) {
    remaining = 0U - remaining;
  }
  double result = 1.0;
  while (true) {
    if ((remaining & 1U) != 0) {
      result *= base;
    }
    remaining >>= 1U;
    if (remaining == 0) {
      return exponent < 0 ? 1.0 / result : result;
    }
    base *= base;
  }
}

bool IsShadowIllusionClone(const int32_t skill_id) {
  return skill_id == skill::SkillIdValue(SkillId::kNightWalker3DarkServant) ||
         (skill_id >=
              skill::SkillIdValue(SkillId::kNightWalker4ShadowIllusion1054) &&
          skill_id <=
              skill::SkillIdValue(SkillId::kNightWalker4ShadowIllusion1056));
}

}  // namespace

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPBaseDamage, 0xD31943,
                           SkillId::kNightWalkerLuckySeven1004,
                           SkillId::kNightWalkerLuckySeven1020) {
  constexpr double kLuckySevenLowLuk = 1.4;
  constexpr double kLuckySevenRate = 5.5;
  const auto luk = static_cast<double>(context.user.luk);
  context.damage = context.Roll(luk * kLuckySevenLowLuk, luk) *
                   kLuckySevenRate * static_cast<double>(context.total_pad) /
                   100.0;
  context.skip_mastery_roll = true;
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamageChain, 0xD3241F,
                           SkillId::kUnknownNightWalkerSkill28,
                           SkillId::kUnknownNightWalkerSkill29) {
  constexpr std::array kBatAffinities{
      SkillId::kNightWalker2BatAffinity,
      SkillId::kNightWalker3BatAffinityIi,
      SkillId::kNightWalker4BatAffinityIii,
  };
  for (const SkillId id : kBatAffinities) {
    const LearnedSkill affinity = context.Skill(id);
    if (affinity.learned()) {
      context.skill_damage += affinity.data().damage();
    }
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamageBonus, 0xD32744,
                           SkillId::kMichael4FourPointAssault) {
  if (context.line == context.lines - 1) {
    context.critical_rate = 100;
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPDamageRate, 0xD339F5,
                           SkillId::kWindBreaker4SongOfHeaven) {
  const int32_t missing =
      context.skill.data.mob_count() - context.attack.mob_count;
  if (missing <= 0) {
    return;
  }
  const double rate =
      PowInt(static_cast<double>(context.skill.data.x()) / 100.0, missing);
  context.damage_rate = util::TruncateToInt32(
      rate * 100.0 - 100.0 + static_cast<double>(context.damage_rate));
}

LONEMS_DAMAGE_BRANCH_JOB(DamageBranchStep::kPDamageRateBonus, 0xD33AD2,
                         JobScope::Branch(Job::kStriker)) {
  if (!job::IsJobBranch(context.user.job, Job::kStriker) ||
      !context.attack.add_attack) {
    return;
  }
  const LearnedSkill mastery = context.Skill(SkillId::kStriker3LinkMastery);
  if (mastery.learned()) {
    context.damage_rate += mastery.data().x();
  }
}

LONEMS_DAMAGE_BRANCH_CTS(DamageBranchStep::kPAfterDamageRate, 0xD33DA6,
                         CharacterTemporaryStat::kBuckShot) {
  const int32_t level =
      context.TemporaryValue(CharacterTemporaryStat::kBuckShot);
  if (level <= 0) {
    return;
  }
  const int32_t reason =
      context.TemporaryReason(CharacterTemporaryStat::kBuckShot);
  double rate = 100.0;
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(reason);
  if (entry != nullptr) {
    rate =
        static_cast<double>(DamageBranchContext::LevelData(entry, level).y());
  }
  if (reason == skill::SkillIdValue(SkillId::kSoulFighter2FallingMoon) ||
      reason ==
          skill::SkillIdValue(SkillId::kSoulFighter4EquinoxCycleFallingMoon)) {
    const LearnedSkill master =
        context.Skill(SkillId::kSoulFighter4MasterOfTheSword);
    if (master.learned()) {
      rate = static_cast<double>(master.data().y());
    }
  }
  context.damage = rate / 100.0 * context.damage;
}

LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPAfterSoul, 0xD3449C) {
  const int32_t clone = context.attack.clone_skill_id;
  if (!IsShadowIllusionClone(clone) ||
      !IsUserCloneSkill(context.skill.skill_id)) {
    return;
  }
  const int32_t rate = context.SkillData(static_cast<SkillId>(clone)).x();
  context.damage = static_cast<double>(rate) * context.damage / 100.0;
}

// Vanish 14100005, String.wz only, on every line under DarkSight
LONEMS_DAMAGE_BRANCH_CTS(DamageBranchStep::kPAfterCritical, 0xD32AC0,
                         CharacterTemporaryStat::kDarkSight) {
  constexpr int32_t kVanishSkillId = 14100005;
  if (context.TemporaryValue(CharacterTemporaryStat::kDarkSight) <= 0) {
    return;
  }
  const LearnedSkill vanish = LearnedId(context.user, kVanishSkillId);
  if (vanish.level > 0 && vanish.entry != nullptr) {
    context.damage = static_cast<double>(LearnedData(vanish).damage()) /
                     util::kPercentDouble * context.damage;
  }
}

}  // namespace lonems::game::combat
