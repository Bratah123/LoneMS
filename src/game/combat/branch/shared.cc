#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

#include "game/character/job.h"
#include "game/combat/calc_damage.h"
#include "game/combat/damage_branch.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "util/numeric.h"

namespace lonems::game::combat {

using character::Job;
using character::JobId;
using character::JobRace;
using mob::MobStatFlag;
using skill::SkillId;

namespace {

bool HasDisablingMobStatus(const DamageBranchContext& context) {
  return context.MobStatusValue(MobStatFlag::kStun) > 0 ||
         context.MobStatusValue(MobStatFlag::kBlind) > 0 ||
         context.MobStatusValue(MobStatFlag::kFreeze) > 0 ||
         context.MobStatusValue(MobStatFlag::kSmite) > 0;
}

bool HasDeadlyChargeForMihile(const DamageBranchContext& context) {
  return character::IsMichaelJob(context.user.job) &&
         context.MobStatusValue(MobStatFlag::kDeadlyCharge) > 0;
}

// get_dodge_skill_id 0xCDA300 table 0x1B095E0
constexpr std::array kDodgeSkills{
    SkillId::kRangerEvasionBoost,     SkillId::kSniperEvasionBoost,
    SkillId::kDual4ShadowMeld,        SkillId::kWildHunter3Flurry,
    SkillId::kWindBreaker3SecondWind,
};

// check_skill_root 0xCD99E0, whose stolen skill case the server version lacks
bool CheckDodgeSkillRoot(const int32_t job, const SkillId id) {
  const bool phantom = character::IsJobBranch(job, Job::kPhantom) ||
                       job == JobId(Job::kPhantomJr);
  return (phantom && IsStealableSkill(skill::SkillIdValue(id))) ||
         skill::CheckSkillRoot(job, skill::SkillIdValue(id));
}

std::optional<SkillId> GetDodgeSkillId(const int32_t job) {
  for (const SkillId id : kDodgeSkills) {
    if (CheckDodgeSkillRoot(job, id)) {
      return id;
    }
  }
  return std::nullopt;
}

std::optional<SkillId> GetDisabledMobPassive(const int32_t job,
                                             const bool with_kaiser) {
  if (character::IsDSlayerJob(job)) {
    return SkillId::kDSlayer3InsultToInjury;
  }
  if (character::IsMichaelJob(job)) {
    return SkillId::kMichael3RighteousIndignation;
  }
  if (with_kaiser && character::IsKaiserJob(job)) {
    return SkillId::kKaiser3AdvancedInnerBlaze;
  }
  return std::nullopt;
}

}  // namespace

LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPCriticalSetup, 0xD3052D) {
  if (!HasDisablingMobStatus(context) && !HasDeadlyChargeForMihile(context)) {
    return;
  }
  const std::optional<SkillId> passive =
      GetDisabledMobPassive(context.user.job, false);
  if (!passive.has_value()) {
    return;
  }
  const LearnedSkill learned = context.Skill(*passive);
  if (learned.learned()) {
    context.critical_rate += std::clamp(learned.data().y(), 0, 100);
  }
}

LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPCriticalSetup, 0xD30824) {
  if (context.user.micro_buff_end_times.empty()) {
    return;
  }
  const std::optional<SkillId> dodge = GetDodgeSkillId(context.user.job);
  if (!dodge.has_value() || *dodge == SkillId::kWindBreaker3SecondWind) {
    return;
  }
  for (const MicroBuffEndTime& buff : context.user.micro_buff_end_times) {
    if (buff.skill_id != skill::SkillIdValue(*dodge)) {
      continue;
    }
    // The client compares 32-bit update times, so the difference wraps
    const auto remain =
        static_cast<int32_t>(static_cast<uint32_t>(context.attack.attack_time) -
                             static_cast<uint32_t>(buff.end_time));
    if (remain <= 0) {
      context.critical_rate = 100;
    }
    return;
  }
}

// is_ignore_pcounter, inlined at 0xD30EB9
LONEMS_DAMAGE_BRANCH_SKILL(
    DamageBranchStep::kPBeforeDarkness, 0xD30EB9,
    SkillId::kPhantom2CarteBlanche, SkillId::kPhantom4CarteNoir,
    SkillId::kSoulFighter4ImpalingRaysDummy, SkillId::kHidden2FoxSpirits9,
    SkillId::kHidden2FoxSpirits10, SkillId::kHidden4FireFoxSpirits110,
    SkillId::kHidden4FireFoxSpirits115, SkillId::kDAvenger4NetherShield,
    SkillId::kUnknownDAvenger4Skill1014, SkillId::kABurster3SoulSeeker1007,
    SkillId::kABurster3SoulSeeker1100, SkillId::kABurster4SoulSeekerExpert,
    SkillId::kResHybrid3AegisSystem, SkillId::kDSlayer4DarkMetamorphosis) {
  if (context.UsedSkillIs(SkillId::kResHybrid3AegisSystem) &&
      !context.Skill(SkillId::kResHybrid3AegisSystem).learned()) {
    return;
  }
  if (context.UsedSkillIs(SkillId::kDSlayer4DarkMetamorphosis) &&
      !context.Skill(SkillId::kDSlayer4DarkMetamorphosisEnhance).learned()) {
    return;
  }
  context.skip_darkness_roll = true;
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPAfterDarkness, 0xD30F7D,
                           SkillId::kDAvenger4NetherShield,
                           SkillId::kUnknownDAvenger4Skill1014,
                           SkillId::kABurster3SoulSeeker1100,
                           SkillId::kABurster3SoulSeeker1007,
                           SkillId::kABurster4SoulSeekerExpert,
                           SkillId::kHidden2FoxSpirits10,
                           SkillId::kHidden4FireFoxSpirits115) {
  if (context.MobStatusValue(MobStatFlag::kPCounter) > 0 ||
      context.MobStatusValue(MobStatFlag::kMCounter) > 0) {
    context.EndLine(1);
  }
}

// sub_C691A0 lists the skills whose prop kills a normal mob outright
LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPAfterHit, 0xD31381,
                           SkillId::kKaiser4DragonBarrage,
                           SkillId::kKaiser4DragonBarrageTransfiguration,
                           SkillId::kZero4AdvancedEarthBreak,
                           SkillId::kZero4AdvancedStormBreak,
                           SkillId::kMercedes3AerialBarrage,
                           SkillId::kCrossbowMasterSnipe,
                           SkillId::kCaptainBrainScrambler) {
  if (context.mob.boss || context.line != 0) {
    return;
  }
  const int32_t roll = util::TruncateToInt32(context.Roll(0.0, 100.0));
  if (roll < context.skill.data.prop()) {
    context.EndLine(context.MobMaxHpDamage());
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(
    DamageBranchStep::kPAfterFixDamage, 0xD316EC,
    SkillId::kHayato4HitokiriStrike, SkillId::kHayato4FalconDive,
    SkillId::kMichael2RadiantDriver, SkillId::kMercedes3GustDive,
    SkillId::kMercedes2RisingRush, SkillId::kStriker3Thunder,
    SkillId::kResHybrid3DiagonalChase, SkillId::kWildHunter3WhiteHeatRush) {
  context.SkipRandom();
}

LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPElement, 0xD31C54) {
  const bool cygnus = character::IsJobRace(context.user.job, JobRace::kCygnus);
  if (!cygnus && !character::IsMercedesJob(context.user.job)) {
    return;
  }
  const LearnedSkill learned =
      context.Skill(cygnus ? SkillId::kNoblesseElementalExpert
                           : SkillId::kMercedes4DefenseBreak);
  if (learned.learned()) {
    context.element_rate =
        1.0 - static_cast<double>(learned.data().x()) / 100.0;
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamage, 0xD32305,
                           SkillId::kABurster4SoulResonance,
                           SkillId::kDAvenger3VitalityVeil) {
  if (context.attack.key_down != 0) {
    context.skill_damage = context.skill.data.x();
  }
}

LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPAfterCritical, 0xD32B6C) {
  const int32_t job = context.user.job;
  const bool slowed =
      (character::IsKaiserJob(job) || character::IsDSlayerJob(job)) &&
      context.MobStatusValue(MobStatFlag::kSpeed) < 0;
  if (!HasDisablingMobStatus(context) && !HasDeadlyChargeForMihile(context) &&
      !slowed) {
    return;
  }
  const std::optional<SkillId> passive = GetDisabledMobPassive(job, true);
  if (!passive.has_value()) {
    return;
  }
  const LearnedSkill learned = context.Skill(*passive);
  if (learned.learned()) {
    context.damage =
        static_cast<double>(learned.data().x()) * context.damage / 100.0 +
        context.damage;
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPAfterCritical, 0xD32CD8,
                           SkillId::kABurster3ShiningStarBurst,
                           SkillId::kResHybrid3CombatSwitchAirWhip) {
  if (context.MobStatusValue(MobStatFlag::kLifting) <= 0) {
    return;
  }
  const int32_t job = context.user.job;
  if ((character::IsAngelicBursterJob(job) &&
       context.UsedSkillIs(SkillId::kABurster3ShiningStarBurst)) ||
      (character::IsXenonJob(job) &&
       context.UsedSkillIs(SkillId::kResHybrid3CombatSwitchAirWhip))) {
    context.damage = context.damage + context.damage;
  }
}

}  // namespace lonems::game::combat
