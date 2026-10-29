#include <algorithm>
#include <cstdint>
#include <cstdlib>

#include "game/character/job.h"
#include "game/combat/calc_damage.h"
#include "game/combat/damage_branch.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

using character::Job;
using mob::MobStatFlag;
using skill::SkillId;
using Cts = stat::CharacterTemporaryStat;

namespace {

// dbl_1AC7C30, the percent divisor of every rate the branches apply
constexpr double kPercent = 100.0;

// 0xD2FE57 caps the PAD Piercing Drive raises
constexpr int32_t kMaxPiercingDrivePad = 99999;

bool IsChanceAttackJob(const int32_t job) {
  return skill::CheckSkillRoot(
      job, skill::SkillIdValue(SkillId::kCrusaderChanceAttack));
}

// get_combo_damage_param 0xCDF280 outside PvP
int32_t GetComboDamageParam(const DamageBranchContext& context,
                            const int32_t combo) {
  // get_combo_damage_param 0xCDF280 adds this to the combo percent
  constexpr int32_t kComboBase = 100;
  if (combo < 1) {
    return 0;
  }
  const LearnedSkill synergy = context.Skill(SkillId::kCrusaderComboSynergy);
  if (synergy.level == 0) {
    return 0;
  }
  const LearnedSkill advanced = context.Skill(SkillId::kHeroAdvancedCombo);
  const LearnedSkill reinforce =
      context.Skill(SkillId::kHeroAdvancedComboAttackReinforce);
  int32_t damage_r = synergy.data().dam_r();
  if (advanced.level != 0) {
    damage_r = util::AddWrapped(damage_r, advanced.data().dam_r());
  }
  if (reinforce.level != 0) {
    damage_r = util::AddWrapped(damage_r, reinforce.data().dam_r());
  }
  const int32_t max_combo =
      advanced.level != 0 ? advanced.data().x() : synergy.data().x();
  return util::AddWrapped(
      util::MulWrapped(std::min(combo, max_combo), damage_r), kComboBase);
}

}  // namespace

LONEMS_DAMAGE_BRANCH_JOB(DamageBranchStep::kPCriticalPassive, 0xD2FB91,
                         JobScope::Exact(Job::kPaladin)) {
  if (context.TemporaryValue(Cts::kChargeBuff) <= 0) {
    return;
  }
  const LearnedSkill blast = context.Skill(SkillId::kPaladinBlast);
  if (!blast.learned()) {
    return;
  }
  const wz::SkillLevelData data = blast.data();
  context.critical_max =
      util::AddWrapped(std::max(data.y(), 0), context.critical_max);
  context.ignore_defense_a10 = static_cast<double>(data.ignore_mobpdp_r());
  context.critical_rate =
      util::AddWrapped(context.critical_rate, std::max(data.cr(), 0));
}

// Piercing Drive takes damR in its far range and cr in its near range
LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPCriticalPassive, 0xD2FCF3,
                           SkillId::kSpearmanPiercingDrive) {
  if (context.attack_distance < 0) {
    return;
  }
  const LearnedSkill drive = context.Skill(SkillId::kSpearmanPiercingDrive);
  if (!drive.learned()) {
    return;
  }
  const wz::SkillLevelData data = drive.data();
  const int32_t near_range = std::abs(data.lt_x() - data.rb_x());
  const int32_t past_rb =
      std::max(context.attack_distance - std::abs(data.rb_x()), 0);
  const int32_t distance = std::min(near_range, past_rb);
  context.attack_distance = distance;
  if (std::abs(data.lt2_x() - data.rb2_x()) <= distance) {
    const int32_t rate = std::clamp(data.dam_r(), 0, 100);
    const int32_t bonus = util::MulWrapped(context.total_pad, rate) / 100;
    const int32_t pad = util::AddWrapped(bonus, context.total_pad);
    if (pad <= 0) {
      context.total_pad = 0;
    } else if (pad >= kMaxPiercingDrivePad) {
      context.total_pad = kMaxPiercingDrivePad;
    } else {
      context.total_pad = pad;
    }
  } else if (data.cr() > 0) {
    context.critical_rate =
        util::AddWrapped(context.critical_rate, std::min(data.cr(), 100));
  }
}

// Final Pact's Reincarnation skips the PImmune roll
LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPBeforeDarkness, 0xD30EC5) {
  if (context.TemporaryValue(Cts::kReincarnation) == 1 &&
      context.TemporaryReason(Cts::kReincarnation) ==
          skill::SkillIdValue(SkillId::kDarkKnightFinalPact19)) {
    context.skip_darkness_roll = true;
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPAfterHit, 0xD31466,
                           SkillId::kPaladinHeavenHammer) {
  if (!context.mob.boss) {
    context.EndLine(1);
  }
}

// is_weapon_charge_skill 0xC696C0 and Blast lower the element rate
LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPElement, 0xD31DCA,
                           SkillId::kPageFlameCharge,
                           SkillId::kPageBlizzardCharge,
                           SkillId::kKnightLightningCharge,
                           SkillId::kPaladinDivineCharge,
                           SkillId::kPaladinBlast) {
  context.element_rate =
      context.element_rate -
      static_cast<double>(context.TemporaryValue(Cts::kElementalReset)) /
          kPercent;
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamageChain, 0xD32367,
                           SkillId::kDragonKnightLaManchaSpear) {
  if (context.attack.key_down > 0) {
    context.skill_damage = context.skill.data.y();
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamageBonus, 0xD32744,
                           SkillId::kHeroRagingBlow1008) {
  if (context.line == context.lines - 1) {
    context.critical_rate = 100;
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamageBonus, 0xD32775,
                           SkillId::kHeroRagingBlow17) {
  if (context.line == context.lines - 1 || context.line == context.lines - 2) {
    context.critical_rate = 100;
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamageBonus, 0xD32799,
                           SkillId::kPageFlameCharge,
                           SkillId::kPageBlizzardCharge,
                           SkillId::kKnightLightningCharge) {
  const LearnedSkill force = context.Skill(SkillId::kPaladinElementalForce);
  if (force.learned()) {
    context.skill_damage =
        util::AddWrapped(context.skill_damage, force.data().x());
  }
}

// The combo orbs, applied to d after the skill percent
LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPBeforeCritical, 0xD32882) {
  const int32_t param = GetComboDamageParam(
      context,
      util::AddWrapped(context.TemporaryValue(Cts::kComboCounter), -1));
  if (param > 0) {
    context.damage = context.damage * (static_cast<double>(param) / kPercent);
  }
}

// Chance Attack against a stunned, blind, frozen or smitten mob
LONEMS_DAMAGE_BRANCH_JOB(DamageBranchStep::kPAfterCritical, 0xD32C42,
                         JobScope::Predicate(&IsChanceAttackJob)) {
  if (context.MobStatusValue(MobStatFlag::kStun) <= 0 &&
      context.MobStatusValue(MobStatFlag::kBlind) <= 0 &&
      context.MobStatusValue(MobStatFlag::kFreeze) <= 0 &&
      context.MobStatusValue(MobStatFlag::kSmite) <= 0) {
    return;
  }
  const LearnedSkill chance = context.Skill(SkillId::kCrusaderChanceAttack);
  if (chance.learned()) {
    context.damage =
        static_cast<double>(chance.data().damage()) / kPercent * context.damage;
  }
}

LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPBeforeInstantDeath, 0xD33197) {
  if (context.TemporaryValue(Cts::kChargeBuff) <= 0) {
    return;
  }
  const LearnedSkill blast = context.Skill(SkillId::kPaladinBlast);
  if (blast.learned()) {
    context.damage =
        context.damage +
        static_cast<double>(blast.data().dam_r()) * context.damage / kPercent;
  }
}

// The charges against a slowed or stunned mob
LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPDamageRate, 0xD334DF,
                           SkillId::kKnightLightningCharge,
                           SkillId::kPaladinDivineCharge) {
  const bool slowed = context.MobStatusValue(MobStatFlag::kSpeed) < 0;
  const bool stunned = context.MobStatusValue(MobStatFlag::kStun) > 0;
  if (slowed ||
      (context.UsedSkillIs(SkillId::kPaladinDivineCharge) && stunned)) {
    context.damage_rate =
        util::AddWrapped(context.damage_rate, context.skill.data.y());
  }
}

// 0xD334DF also reads MobStat +692 nTotalDotCount, which the server lacks
LONEMS_DAMAGE_BRANCH_UNPORTED(0xD334DF, SkillId::kPageBlizzardCharge,
                              SkillId::kPaladinDivineCharge) {
  if (mob.FindStatus(MobStatFlag::kBurned) == nullptr) {
    return false;
  }
  if (skill.skill_id == skill::SkillIdValue(SkillId::kPageBlizzardCharge)) {
    return true;
  }
  const CalcDamageMobStatus* speed = mob.FindStatus(MobStatFlag::kSpeed);
  const CalcDamageMobStatus* stun = mob.FindStatus(MobStatFlag::kStun);
  return (speed == nullptr || speed->value >= 0) &&
         (stun == nullptr || stun->value <= 0);
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPAfterPierrot, 0xD343DD,
                           SkillId::kDarkKnightGungnirDescent) {
  const double defense = std::max(kPercent - context.defense, 0.0);
  const int32_t bonus =
      util::MulWrapped(context.skill.data.x(), context.user.basic_max_hp / 100);
  context.damage =
      defense * static_cast<double>(bonus) / kPercent + context.damage;
}

}  // namespace lonems::game::combat
