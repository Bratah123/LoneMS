#include <algorithm>
#include <cstdint>

#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/damage_branch.h"
#include "game/constants/job/aran_constants.h"
#include "game/job/job.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

using job::Job;
using job::JobId;
using mob::MobStatFlag;
using skill::SkillId;
using stat::CharacterTemporaryStat;

namespace {

// CSkillInfo::GetAdvancedAttackCountByHyper 0xCE13C0 clamps the lines to this
constexpr int32_t kMaxAdvancedAttackCount = 15;

bool IsFrozenByComboTempest(const DamageBranchContext& context) {
  return context.MobStatusValue(MobStatFlag::kFreeze) != 0 &&
         context.MobStatusReason(MobStatFlag::kFreeze) ==
             skill::SkillIdValue(SkillId::kAran4ComboTempest);
}

}  // namespace

LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPCriticalPassive, 0xD2F80F) {
  const LearnedSkill insight = context.Skill(SkillId::kHidden4CriticalInsight);
  if (!insight.learned()) {
    return;
  }
  const wz::SkillLevelData data = insight.data();
  if (context.mob.hp_percent <= data.x()) {
    context.critical_rate += data.y();
  }
}

LONEMS_DAMAGE_BRANCH_CTS(DamageBranchStep::kPCriticalPassive, 0xD30175,
                         CharacterTemporaryStat::kComboAbilityBuff) {
  const int32_t combo =
      context.TemporaryValue(CharacterTemporaryStat::kComboAbilityBuff);
  if (combo <= 0) {
    return;
  }
  const LearnedSkill ability =
      context.Skill(context.user.job == JobId(Job::kLegend)
                        ? SkillId::kLegendTutorialSkill18
                        : SkillId::kAran3AdvancedComboAbility);
  if (!ability.learned()) {
    return;
  }
  const wz::SkillLevelData data = ability.data();
  const int32_t stacks =
      std::min(data.x(), combo / constants::kComboAbilityComboPerStack);
  context.critical_rate += std::clamp(stacks * data.y(), 0, 100);
  context.critical_min += data.damage() * stacks;
}

LONEMS_DAMAGE_BRANCH_CTS(DamageBranchStep::kPCriticalSetup, 0xD30448,
                         CharacterTemporaryStat::kFinalJudgement) {
  if (context.TemporaryValue(CharacterTemporaryStat::kFinalJudgement) != 1) {
    return;
  }
  const LearnedSkill draw = context.Skill(SkillId::kPhantom4FinalJudgmentDraw);
  if (!draw.learned()) {
    return;
  }
  const int32_t rate = draw.data().v();
  if (rate > 0) {
    context.critical_rate += std::min(rate, 100);
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPCriticalSetup, 0xD306C4,
                           SkillId::kMercedes4SpikesRoyale) {
  context.critical_rate = 100;
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPLineCount, 0xD30980,
                           SkillId::kAran4ComboTempest,
                           SkillId::kCrossbowMasterSnipe,
                           SkillId::kCaptainBrainScrambler) {
  if (context.mob.boss) {
    return;
  }
  context.lines = 1;
  if (!context.UsedSkillIs(SkillId::kAran4ComboTempest) ||
      context.Skill(SkillId::kAran4ComboTempest).level <= 0) {
    return;
  }
  const LearnedSkill bonus = context.Skill(SkillId::kAran4ComboTempestBonus);
  if (bonus.learned()) {
    context.lines = std::clamp(1 + std::max(bonus.data().attack_count(), 0), 0,
                               kMaxAdvancedAttackCount);
  }
}

LONEMS_DAMAGE_BRANCH_CTS(DamageBranchStep::kPBeforeDarkness, 0xD30F03,
                         CharacterTemporaryStat::kLarkness) {
  const int32_t reason =
      context.TemporaryReason(CharacterTemporaryStat::kLarkness);
  if (reason == skill::SkillIdValue(SkillId::kLuminousJrEquilibrium219) ||
      reason == skill::SkillIdValue(SkillId::kLuminousJrEquilibrium220)) {
    context.skip_darkness_roll = true;
  }
}

LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPBeforeDarkness, 0xD30F28) {
  if (IsFrozenByComboTempest(context)) {
    context.skip_darkness_roll = true;
  }
}

LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPAfterFixDamage, 0xD31690) {
  if (IsFrozenByComboTempest(context)) {
    context.EndLine(context.MobMaxHpDamage());
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPAfterFixDamage, 0xD316C3,
                           SkillId::kAran4ComboTempest) {
  if (!context.mob.boss) {
    context.EndLine(1);
  }
}

// CalcDamage_ApplyWeaponChargeElemAttr 0xD03F00: Snow Charge, after the generic
LONEMS_DAMAGE_BRANCH_CTS(DamageBranchStep::kPBeforeDefense, 0xD31F52,
                         CharacterTemporaryStat::kWeaponCharge) {
  if (context.TemporaryValue(CharacterTemporaryStat::kWeaponCharge) == 0 ||
      context.TemporaryReason(CharacterTemporaryStat::kWeaponCharge) !=
          skill::SkillIdValue(SkillId::kAran2SnowCharge)) {
    return;
  }
  const LearnedSkill charge = context.Skill(SkillId::kAran2SnowCharge);
  if (charge.level == 0) {
    return;
  }
  const wz::SkillLevelData data =
      DamageBranchContext::LevelData(charge.entry, charge.level);
  const double element_rate = static_cast<double>(data.z()) / 100.0;
  const double multiplier = static_cast<double>(data.damage()) / 100.0;
  constexpr size_t kIceElement = 1;
  const int32_t attribute =
      context.ignore_resist ? 0 : context.mob.damaged_elem_attr[kIceElement];
  const auto cap =
      static_cast<int32_t>(int64_t{context.cap_base} +
                           DamageBranchContext::DamageOver(charge.entry, data));
  context.damage =
      GetElementDamage(multiplier * context.damage, attribute, element_rate,
                       0.0, cap, context.element_scale, context.element_reset);
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamage, 0xD3229C,
                           SkillId::kMercedes2FinalAttackDualBowguns) {
  if (context.line == 1) {
    context.skill_damage = context.skill.data.x();
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamage, 0xD322BF,
                           SkillId::kMercedes4AdvancedFinalAttack) {
  if (context.line == 1) {
    context.skill_damage = context.skill.data.x();
  }
}

LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPDamageRate, 0xD336BE) {
  const CalcDamageMobStatus* status =
      context.MobStatus(MobStatFlag::kAddDamParty);
  if (status == nullptr || status->value <= 0) {
    return;
  }
  const bool party =
      context.user.party_id != 0 && status->party_id == context.user.party_id;
  if (!party && status->owner_character_id != context.user.character_id) {
    return;
  }
  context.damage_rate += context.UsedSkillIs(SkillId::kMercedes3GustDive) &&
                                 context.skill.level > 0
                             ? context.skill.data.y()
                             : status->value;
}

LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPDamageRate, 0xD33718) {
  const CalcDamageMobStatus* status =
      context.MobStatus(MobStatFlag::kAddDamSkill);
  if (status == nullptr || status->value <= 0) {
    return;
  }
  if (status->reason == skill::SkillIdValue(SkillId::kHidden4SoulSplitter) ||
      (context.skill.skill_id != 0 &&
       status->reason == context.skill.skill_id)) {
    context.damage_rate += status->value;
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPDamageRateBonus, 0xD33BA9,
                           SkillId::kMercedes3StunningStrikes,
                           SkillId::kMercedes4StaggeringStrikes) {
  if (context.MobStatusValue(MobStatFlag::kStun) > 0) {
    context.damage_rate += context.skill.data.x();
  }
}

}  // namespace lonems::game::combat
