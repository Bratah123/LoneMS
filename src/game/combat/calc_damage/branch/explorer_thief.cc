#include <cstdint>

#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/damage_branch.h"
#include "game/job/job.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

using mob::MobStatFlag;
using skill::SkillId;
using Cts = stat::CharacterTemporaryStat;

namespace {

// dbl_1AC7C30, the percent divisor of every rate the branches apply
constexpr double kPercent = 100.0;

// 0xD338CA adds Assassinate's kp from this many Killing Points on
constexpr int32_t kAssassinateKillingPoints = 3;

}  // namespace

// A countering mob takes 1 from these, before the hit roll
LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPAfterDarkness, 0xD30F7D,
                           SkillId::kShadowerShadowVeil,
                           SkillId::kAssassinAssassinMark12,
                           SkillId::kNightLordNightLordMark19) {
  if (context.MobStatusValue(MobStatFlag::kPCounter) > 0 ||
      context.MobStatusValue(MobStatFlag::kMCounter) > 0) {
    context.EndLine(1);
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPBaseDamage, 0xD31943,
                           SkillId::kRogueLuckySeven) {
  // 0xD3194C: Lucky Seven rolls LUK x 1.4 to LUK x 1, times 5.5 PAD
  constexpr double kLuckyMinRate = 1.4;
  constexpr double kLuckyPadRate = 5.5;
  const double luk = static_cast<double>(context.user.luk);
  context.damage = context.Roll(kLuckyMinRate * luk, luk) * kLuckyPadRate *
                   static_cast<double>(context.total_pad) / kPercent;
  context.skip_mastery_roll = true;
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPBeforeDefense, 0xD3206E,
                           SkillId::kThiefMasterPhaseDash) {
  context.skip_defense = true;
}

// Mark of the Night Lord adds x of the passive Mark per character level
LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamageBonus, 0xD3260C,
                           SkillId::kAssassinAssassinMark12,
                           SkillId::kNightLordNightLordMark19) {
  const SkillId mark = context.UsedSkillIs(SkillId::kNightLordNightLordMark19)
                           ? SkillId::kNightLordNightLordMark18
                           : SkillId::kAssassinAssassinMark11;
  context.skill_damage =
      util::AddWrapped(util::MulWrapped(context.user.character_level,
                                        context.SkillData(mark).x()),
                       context.skill_damage);
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamageBonus, 0xD32702,
                           SkillId::kUnknownThiefMasterSkill14) {
  if (!skill::CheckSkillRoot(
          context.user.job,
          skill::SkillIdValue(SkillId::kThiefMasterMesoMastery))) {
    return;
  }
  const LearnedSkill mastery = context.Skill(SkillId::kThiefMasterMesoMastery);
  if (mastery.learned()) {
    context.skill_damage =
        util::AddWrapped(context.skill_damage, mastery.data().x());
  }
}

// Advanced Dark Sight raises the damage while hidden
LONEMS_DAMAGE_BRANCH_JOB(DamageBranchStep::kPAfterCritical, 0xD32B2B,
                         JobScope::Predicate(&job::IsDualJob)) {
  if (context.TemporaryValue(Cts::kDarkSight) <= 0) {
    return;
  }
  const LearnedSkill dark_sight =
      context.Skill(SkillId::kDual4AdvancedDarkSight);
  if (dark_sight.learned()) {
    context.damage =
        static_cast<double>(util::AddWrapped(dark_sight.data().y(), 100)) /
        kPercent * context.damage;
  }
}

LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPAfterReincarnation, 0xD32FC1) {
  const int32_t final_cut = context.TemporaryValue(Cts::kFinalCut);
  if (final_cut != 0 && !context.UsedSkillIs(SkillId::kDual5FinalCut)) {
    context.damage = static_cast<double>(final_cut) * context.damage / kPercent;
  }
}

// Assassinate keeps its Killing Point and Dark Sight bonus for one more hit
LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPDamageRate, 0xD3388C) {
  if (!context.UsedSkillIsAny({SkillId::kShadowerAssassinate1014,
                               SkillId::kShadowerAssassinate1016})) {
    if (context.state != nullptr) {
      context.state->assassinate = {};
    }
    return;
  }
  DamageBranchState unkept_state;
  DamageBranchState& state =
      context.state != nullptr ? *context.state : unkept_state;
  bool& killing_point = state.assassinate[0];
  bool& dark_sight = state.assassinate[1];
  const wz::SkillLevelData& data = context.skill.data;
  const bool single_hit = context.attack.attack_count == 1;
  if (context.TemporaryValue(Cts::kKillingPoint) >= kAssassinateKillingPoints) {
    killing_point = true;
    context.damage_rate = util::AddWrapped(context.damage_rate, data.kp());
  } else if (single_hit && killing_point) {
    killing_point = false;
    context.damage_rate = util::AddWrapped(context.damage_rate, data.kp());
  }
  if (context.TemporaryValue(Cts::kDarkSight) != 0) {
    dark_sight = true;
    context.damage_rate = util::AddWrapped(context.damage_rate, data.x());
  } else if (single_hit && dark_sight) {
    dark_sight = false;
    context.damage_rate = util::AddWrapped(context.damage_rate, data.x());
  }
}

}  // namespace lonems::game::combat
