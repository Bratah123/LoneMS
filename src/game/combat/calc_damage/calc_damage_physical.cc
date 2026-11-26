#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/combat/calc_damage/damage_branch.h"
#include "game/item/body_part.h"
#include "game/job/job.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {
namespace {

struct PDamageLineSlices {
  ActiveDamageBranchSlice after_hit_before_entry;
  ActiveDamageBranchSlice after_hit_with_entry;
  ActiveDamageBranchSlice element_before_reset;
  ActiveDamageBranchSlice element_after_reset;
  ActiveDamageBranchSlice skill_damage_no_entry;
  ActiveDamageBranchSlice skill_damage_bonus_before_boss;
  ActiveDamageBranchSlice skill_damage_bonus_after_boss;
  ActiveDamageBranchSlice before_critical_pre_enrage;
  ActiveDamageBranchSlice before_critical_post_enrage;
  ActiveDamageBranchSlice damage_rate_0;
  ActiveDamageBranchSlice damage_rate_1;
  ActiveDamageBranchSlice damage_rate_2;
  ActiveDamageBranchSlice damage_rate_3;
  ActiveDamageBranchSlice damage_rate_4;
  ActiveDamageBranchSlice damage_rate_5;
  ActiveDamageBranchSlice damage_rate_6;
  ActiveDamageBranchSlice cap_before_fatality;
  ActiveDamageBranchSlice cap_after_fatality;
};

// The PDamageForPvM locals DamageBranchContext does not hold
struct PDamageLocals {
  const MDamageInput& extra;
  // v597, nullptr when the attack has no skill
  const wz::SkillEntry* entry;
  // GetLevelData(v597, nSLV), empty when entry is null
  wz::SkillLevelData data;
  // v635, half the PSD sudden death rate on a mob neither boss nor minion
  double sudden_death_r = 0.0;
  // inc_soul_damage, get_inc_soul_damage of the soul dungeon mob
  int32_t soul_rate = 0;
  // HIBYTE(v609), the line started on a random slot a line already used
  bool used_slot_again = false;
  // v676 / v677, the random slots a line already started on
  std::array<bool, kCalcDamageRandomCount> used_random_slots{};
  bool is_except_bow_penalty = false;
  bool is_inflation_skill = false;
  bool is_penalty_action = false;
  bool is_ignore_resist_job = false;
  bool is_mirror_excepted = false;
  bool is_skill_cast_item_skill = false;
  double element_add = 0.0;
  PDamageLineSlices slices{};
};

// ----- Setup, 0xD2F180 .. 0xD30BA0 -----

// PDamageForPvM: action 88 takes its critical base from the used skill
constexpr int32_t kSkillCriticalAction = 88;
// SoulGazeCriDamR n holds the critical max from bit 16, the min below
constexpr int32_t kSoulGazeMaxShift = 16;
constexpr int32_t kSoulGazeMinMask = 0xFFFF;
// PDamageForPvM 0xD2FAC6: JaguarSummoned adds n from bit 8 to the critical min
constexpr int32_t kJaguarCriticalMinShift = 8;

// PDamageForPvM 0xD2F80F, where the critical base ends
constexpr uint32_t kPBaseCriticalEnd = 0xD2F80F;
// PDamageForPvM 0xD2F898, where the SharpEyes read starts
constexpr uint32_t kPSharpEyes = 0xD2F898;
// PDamageForPvM 0xD2FAD2, the first critical passive after JaguarSummoned
constexpr uint32_t kPAfterJaguarSummoned = 0xD2FAD2;
// PDamageForPvM 0xD303D1 reads IncCriticalRate
constexpr uint32_t kPIncCriticalRate = 0xD303D1;
// PDamageForPvM 0xD3065D, where the 5110011 boss critical rate starts
constexpr uint32_t kPBossCriticalRate = 0xD3065D;

// get_shadow_parter_skillid 0xD07550, the skills in the order it tries them
constexpr std::array kShadowPartnerSkills = {
    SkillId::kThiefMasterShadowPartner,  SkillId::kHermitShadowPartner,
    SkillId::kNightWalker3ShadowPartner, SkillId::kDual4MirrorImage,
    SkillId::kDSlayer4BlueBlood,         SkillId::kResHybrid3ManifestProjector,
    SkillId::kStriker4ArcCharger,
};

// get_shadow_parter_skillid 0xD07550
[[nodiscard]] std::optional<SkillId> GetShadowPartnerSkillId(
    const int32_t job) {
  for (const SkillId id : kShadowPartnerSkills) {
    if (CheckSkillRootOrStolen(job, id)) {
      return id;
    }
  }
  return std::nullopt;
}

// PDamageForPvM up to the critical base: the partner, the totals and the cap
void SetUpPhysicalTotals(DamageBranchContext& context, PDamageLocals& locals) {
  const CalcDamageUser& user = context.user;
  const CalcDamageAttack& attack = context.attack;
  const std::optional<SkillId> partner = GetShadowPartnerSkillId(user.job);
  if (partner.has_value()) {
    const LearnedSkill learned = Learned(user, *partner);
    context.shadow_partner_entry = learned.entry;
    context.shadow_partner_level = learned.level;
  }
  if (!context.mob.boss && !context.mob.minion) {
    locals.sudden_death_r =
        static_cast<double>(user.psd.sudden_death_r) * kSuddenDeathShare;
  }
  context.total_acc = user.total_acc;
  context.total_pad = user.total_pad;
  context.total_mad = user.total_mad;
  context.cap_base = util::AddWrapped(
      user.psd.inc_max_dam,
      util::AddWrapped(
          util::AddWrapped(
              user.inc_max_damage,
              Temporary(user, CharacterTemporaryStat::kIncMaxDamage)),
          Temporary(user, CharacterTemporaryStat::kIndieMaxDamageOver)));
  context.mastery = attack.mastery;
}

// PDamageForPvM: the critical base, the passives and the critical setup
void SetUpPhysicalCritical(DamageBranchContext& context,
                           const PDamageLocals& locals,
                           const ActiveDamageBranches& branches) {
  const CalcDamageUser& user = context.user;
  const CalcDamageAttack& attack = context.attack;
  const CalcDamageAdditional& additional = locals.extra.additional;
  int32_t critical_min_base = attack.critical_damage;
  if (attack.action == kSkillCriticalAction) {
    context.critical_rate =
        util::AddWrapped(locals.data.prop(), kBaseCriticalRate);
    critical_min_base = locals.data.critical_damage_min();
  } else {
    context.critical_rate =
        util::AddWrapped(attack.critical_rate, kBaseCriticalRate);
  }
  context.critical_min = util::AddWrapped(critical_min_base, kBaseCriticalMin);
  branches.RunRange(DamageBranchStep::kPCriticalPassive, kPBaseCriticalEnd,
                    kPSharpEyes, context);
  const int32_t sharp_eyes =
      Temporary(user, CharacterTemporaryStat::kSharpEyes);
  context.critical_rate = util::AddWrapped(
      context.critical_rate,
      util::AddWrapped(
          util::AddWrapped(
              Temporary(user, CharacterTemporaryStat::kIndieCr),
              Temporary(user, CharacterTemporaryStat::kHowlingCritical)),
          ClampRate(sharp_eyes >> kCriticalPackRateShift)));
  context.critical_max = util::AddWrapped(
      util::AddWrapped(Temporary(user, CharacterTemporaryStat::kIndieCrMax),
                       sharp_eyes & kCriticalPackMaxMask),
      kBaseCriticalMax);
  const int32_t bulls_eye = Temporary(user, CharacterTemporaryStat::kBullsEye);
  context.critical_rate = util::AddWrapped(
      context.critical_rate, ClampRate(bulls_eye >> kCriticalPackRateShift));
  context.critical_max =
      util::AddWrapped(context.critical_max, bulls_eye & kCriticalPackMaxMask);
  context.critical_rate = util::AddWrapped(context.critical_rate,
                                           ClampRate(additional.critical_rate));
  context.critical_min = util::AddWrapped(
      context.critical_min,
      util::AddWrapped(Temporary(user, CharacterTemporaryStat::kIndieCrMin),
                       additional.critical_min));
  context.critical_rate = util::AddWrapped(
      context.critical_rate,
      ClampRate(Temporary(user, CharacterTemporaryStat::kItemCritical)));
  context.critical_max = util::AddWrapped(
      context.critical_max, AtLeastZero(user.inc_critical_damage_max));
  context.critical_min = util::AddWrapped(
      context.critical_min, AtLeastZero(user.inc_critical_damage_min));
  const int32_t soul_gaze =
      Temporary(user, CharacterTemporaryStat::kSoulGazeCriDamR);
  context.critical_max = util::AddWrapped(
      context.critical_max, ClampRate(soul_gaze >> kSoulGazeMaxShift));
  context.critical_min = util::AddWrapped(
      context.critical_min, ClampRate(soul_gaze & kSoulGazeMinMask));
  // The 0xD2F32D UnityOfPower extra is added here, at 0xD2FA5E
  branches.RunRange(DamageBranchStep::kPCriticalPassive, kPDamageForPvMBegin,
                    kPBaseCriticalEnd, context);
  context.critical_rate = util::AddWrapped(
      context.critical_rate,
      ClampRate(Temporary(user, CharacterTemporaryStat::kCriticalGrowing)));
  const int32_t jaguar =
      Temporary(user, CharacterTemporaryStat::kJaguarSummoned);
  if (jaguar > 0) {
    context.critical_min = util::AddWrapped(context.critical_min,
                                            jaguar >> kJaguarCriticalMinShift);
  }
  branches.RunRange(DamageBranchStep::kPCriticalPassive, kPAfterJaguarSummoned,
                    kPDamageForPvMEnd, context);
  const int32_t enraged_min = util::AddWrapped(
      context.critical_min,
      ClampRate(Temporary(user, CharacterTemporaryStat::kEnrageCrDamMin)));
  context.critical_min = util::AddWrapped(
      enraged_min,
      util::MulWrapped(enraged_min, user.critical_damage) / util::kPercent32);
  for (const int32_t source :
       {user.critical_prob,
        Temporary(user, CharacterTemporaryStat::kCriticalBuff),
        Temporary(user, CharacterTemporaryStat::kEnrageCr), user.psd.cr}) {
    context.critical_rate =
        util::AddWrapped(context.critical_rate, ClampRate(source));
  }
  branches.RunRange(DamageBranchStep::kPCriticalSetup, kPDamageForPvMBegin,
                    kPIncCriticalRate, context);
  context.critical_rate = util::AddWrapped(
      context.critical_rate,
      ClampRate(Temporary(user, CharacterTemporaryStat::kIncCriticalRate)));
  if (Temporary(user, CharacterTemporaryStat::kJudgement) ==
      kJudgementCriticalMode) {
    context.critical_rate = util::AddWrapped(
        context.critical_rate,
        ClampRate(TemporaryExtra(user, CharacterTemporaryStat::kJudgement, 0)));
  }
  branches.RunRange(DamageBranchStep::kPCriticalSetup, kPIncCriticalRate,
                    kPBossCriticalRate, context);
  if (context.mob.boss) {
    context.critical_rate =
        util::AddWrapped(attack.boss_critical_rate, context.critical_rate);
  }
  branches.RunRange(DamageBranchStep::kPCriticalSetup, kPBossCriticalRate,
                    kPDamageForPvMEnd, context);
}

// PDamageForPvM 0xD3093B: the critical damage, the lines, defense and soul
void FinishPhysicalSetup(DamageBranchContext& context, PDamageLocals& locals,
                         const ActiveDamageBranches& branches) {
  const CalcDamageUser& user = context.user;
  const CalcDamageMob& mob = context.mob;
  const CalcDamageAttack& attack = context.attack;
  const int32_t hit_critical = context.MobStatusValue(MobStatFlag::kHitCriDamR);
  if (hit_critical > 0) {
    context.critical_min = util::AddWrapped(context.critical_min, hit_critical);
    context.critical_max = util::AddWrapped(context.critical_max, hit_critical);
  }
  context.critical_min =
      util::AddWrapped(context.critical_min, user.psd.cd_min);
  context.critical_max =
      util::AddWrapped(context.critical_max, user.psd.cd_max);
  branches.Run(DamageBranchStep::kPLineCount, context);
  context.lines =
      std::clamp(context.lines, 0, static_cast<int32_t>(kMaxAttackHits));
  if (attack.shadow_partner) {
    context.shadow_damage.fill(0);
  }
  locals.used_random_slots.fill(false);
  const double charisma_ignore =
      std::min(GetCharismaIgnoreDefense(user.charisma), util::kPercentDouble);
  context.defense =
      ApplyIgnoreMobDef(true, user, context.skill, mob, charisma_ignore,
                        util::TruncateToInt32(context.ignore_defense_a10), 0,
                        util::TruncateToInt32(context.ignore_defense_a12));
  context.soul_damage_r = 0;
  locals.soul_rate = 0;
  const int32_t mob_job_category = locals.extra.mob.mob_job_category;
  if (attack.soul_dungeon && static_cast<uint32_t>(mob_job_category) <=
                                 static_cast<uint32_t>(kMaxSoulType)) {
    locals.soul_rate =
        GetIncSoulDamage(job::GetJobCategory(user.job), mob_job_category);
    context.soul_damage_r = locals.soul_rate;
  }
  context.critical_max = util::AddWrapped(
      context.critical_max,
      util::MulWrapped(context.critical_max,
                       Temporary(user, CharacterTemporaryStat::kIndieCrMaxR)) /
          util::kPercent32);
  branches.Run(DamageBranchStep::kPBeforeLines, context);
}

// PDamageForPvM 0xD2F180 up to the line loop 0xD30BA0
void SetUpPhysicalAttack(DamageBranchContext& context, PDamageLocals& locals,
                         const ActiveDamageBranches& branches) {
  SetUpPhysicalTotals(context, locals);
  SetUpPhysicalCritical(context, locals, branches);
  FinishPhysicalSetup(context, locals, branches);
}

// ----- Line prefix and base damage, 0xD30BA0 .. 0xD32173 -----

// PDamageForPvM nAttackType 3 (body attack) is never sealed
constexpr int32_t kSealFreeAttackType = 3;
// PDamageForPvM dbl_1AC7888, a shadow partner copy of a fixed damage line
constexpr double kFixedShadowPartnerShare = 0.2;
// PDamageForPvM dbl_1AC81E0, a Darkness roll above it misses
constexpr double kDarknessMissRoll = 20.0;
// PDamageForPvM dbl_1B0B068, the high end of the randoms a miss skips
constexpr double kSkippedRandomsMax = 9.0;
// PDamageForPvM: a darkness miss skips the randoms past the roll plus one
constexpr int32_t kSkippedRandomsBase = 1;
// PDamageForPvM 0xD31876: LifeTidal n 3 takes the base from CalcDamageByHP
constexpr int32_t kLifeTidalHpMode = 3;
// PDamageForPvM dbl_1AC7888, the wand and staff share of a physical line
constexpr double kMagicWeaponPhysicalShare = 0.2;
// PDamageForPvM dbl_1AFBA90, the bow penalty off a shoot action
constexpr double kBowMeleeShare = 0.6;
// PDamageForPvM dbl_1AEC280: is_pronestab_action 0x560710's share of a line
constexpr double kPenaltyActionShare = 0.1;
// is_pronestab_action 0x560710, the two actions whose line is cut to a tenth
constexpr std::array<int32_t, 2> kPenaltyActions = {24, 66};
// PDamageForPvM: the start of GetElemResetByInsight 0xD31D3D
constexpr uint32_t kPElementResetAddress = 0xD31D3D;
// PDamageForPvM: the attack's skill entry check 0xD3143E
constexpr uint32_t kPAfterHitEntryAddress = 0xD3143E;

// is_except_bow_penalty_skill 0xC6CBF0: Wind Archer roots
constexpr std::array<Job, 4> kBowPenaltyFreeWindBreakerRoots = {
    Job::kWindBreaker, Job::kWindBreaker2, Job::kWindBreaker3,
    Job::kWindBreaker4};
// is_adventurer_archor 0x4A10F0, which is_except_bow_penalty_skill checks
constexpr std::array<Job, 7> kBowPenaltyFreeArcherRoots = {
    Job::kArcher,      Job::kHunter, Job::kRanger,        Job::kBowMaster,
    Job::kCrossbowman, Job::kSniper, Job::kCrossbowMaster};

// is_except_bow_penalty_skill 0xC6CBF0
[[nodiscard]] bool IsExceptBowPenaltySkill(const int32_t skill_id) {
  const int32_t root = skill::GetSkillRoot(skill_id);
  return std::ranges::contains(kBowPenaltyFreeWindBreakerRoots, root, JobId) ||
         job::IsJobBranch(root, Job::kWildHunter) ||
         std::ranges::contains(kBowPenaltyFreeArcherRoots, root, JobId);
}

// is_ignoreresist_job 0xD01270: the page line ignores a boss's resistance
constexpr std::array<Job, 3> kIgnoreResistJobs = {Job::kPage, Job::kKnight,
                                                  Job::kPaladin};

[[nodiscard]] bool IsIgnoreResistJob(const int32_t job) {
  return std::ranges::contains(kIgnoreResistJobs, job, JobId);
}

// aDamage[line] = value and the goto to the loop end, LABEL_355
[[nodiscard]] bool EndPhysicalLine(DamageBranchContext& context,
                                   const int32_t value) {
  context.EndLine(value);
  return true;
}

// PDamageForPvM 0xD31578: a Darkness miss is 0 and skips 1 to 10 randoms
[[nodiscard]] bool MissByDarkness(DamageBranchContext& context) {
  const double skipped =
      GetRand(context.RandomAt(context.idx), 0.0, kSkippedRandomsMax);
  context.idx =
      context.idx + util::TruncateToInt32(skipped) + kSkippedRandomsBase;
  return EndPhysicalLine(context, 0);
}

// PDamageForPvM 0xD30BA0 .. 0xD31700: a line before the base damage
[[nodiscard]] bool RunPhysicalLinePrefix(DamageBranchContext& context,
                                         PDamageLocals& locals,
                                         const ActiveDamageBranches& branches) {
  const CalcDamageUser& user = context.user;
  const CalcDamageMob& mob = context.mob;
  const CalcDamageAttack& attack = context.attack;
  const int32_t skill_id = context.skill.skill_id;
  const size_t slot = static_cast<size_t>(context.idx) % kCalcDamageRandomCount;
  locals.used_slot_again = locals.used_random_slots[slot];
  locals.used_random_slots[slot] = true;
  context.used_slot_again = locals.used_slot_again;
  const uint32_t line_random = context.randoms[slot];

  branches.Run(DamageBranchStep::kPLineBegin, context);
  if (context.line_done) {
    return true;
  }
  if (!attack.invincible &&
      context.MobStatusValue(MobStatFlag::kInvincible) != 0) {
    return EndPhysicalLine(context, 0);
  }
  if (mob.fixed_damage != 0) {
    int32_t line =
        GetFixedDamage(user, skill_id, context.skill.level, mob.fixed_damage,
                       line_random, locals.extra.target_plus);
    context.SkipRandom();
    if (Temporary(user, CharacterTemporaryStat::kShadowPartner) != 0 &&
        attack.shadow_partner && !locals.is_mirror_excepted &&
        context.line >= attack.attack_count) {
      line = util::TruncateToInt32(static_cast<double>(line) *
                                   kFixedShadowPartnerShare);
    }
    return EndPhysicalLine(context, StarForceLine(attack, line));
  }

  context.skip_darkness_roll = false;
  branches.Run(DamageBranchStep::kPBeforeDarkness, context);
  if (context.line_done) {
    return true;
  }
  // CalcDamage::CalcPImmune 0xD03CB0: PImmune holds while roll > RespectPImmune
  if (!context.skip_darkness_roll) {
    const bool immune =
        (mob.unknown_immune_696 ||
         (context.MobStatusValue(MobStatFlag::kPImmune) != 0 &&
          static_cast<int32_t>(line_random %
                               static_cast<uint32_t>(util::kPercent32)) >
              Temporary(user, CharacterTemporaryStat::kRespectPImmune))) &&
        Temporary(user, CharacterTemporaryStat::kIgnoreAllImmune) == 0;
    context.SkipRandom();
    if (immune) {
      return EndPhysicalLine(context, kImmuneLine);
    }
  }
  branches.Run(DamageBranchStep::kPAfterDarkness, context);
  if (context.line_done) {
    return true;
  }

  if (attack.attack_type != kSealFreeAttackType && skill_id != 0 &&
      Temporary(user, CharacterTemporaryStat::kSeal) != 0) {
    return EndPhysicalLine(context, 0);
  }
  const int32_t hit =
      GetHitRate(context.total_acc, std::clamp(mob.eva, 0, kMaxMobEva),
                 GetModifiedLevel(user), mob.level, user.psd.ar,
                 Temporary(user, CharacterTemporaryStat::kACCR));
  if (!attack.invincible &&
      static_cast<double>(hit) < context.Roll(util::kPercentDouble, 0.0)) {
    return EndPhysicalLine(context, 0);
  }
  branches.RunSlice(locals.slices.after_hit_before_entry, context);
  if (context.line_done) {
    return true;
  }

  if (locals.entry != nullptr) {
    branches.RunSlice(locals.slices.after_hit_with_entry, context);
    if (context.line_done) {
      return true;
    }
    const int32_t fix_damage = locals.data.fix_damage();
    if (fix_damage != 0) {
      int32_t line = fix_damage;
      if (attack.soul_dungeon) {
        if (Temporary(user, CharacterTemporaryStat::kDarkness) != 0 &&
            context.Roll(util::kPercentDouble, 0.0) > kDarknessMissRoll) {
          return MissByDarkness(context);
        }
        if (locals.soul_rate > 0) {
          line = util::TruncateToInt32(static_cast<double>(fix_damage) *
                                       static_cast<double>(locals.soul_rate) /
                                       util::kPercentDouble);
        }
      }
      return EndPhysicalLine(context, StarForceLine(attack, line));
    }
  }

  if (Temporary(user, CharacterTemporaryStat::kDarkness) != 0 &&
      context.Roll(util::kPercentDouble, 0.0) > kDarknessMissRoll) {
    return MissByDarkness(context);
  }
  branches.Run(DamageBranchStep::kPAfterFixDamage, context);
  return context.line_done;
}

// PDamageForPvM 0xD31700 .. 0xD32173: the base damage through the defense
[[nodiscard]] bool CalcPhysicalBaseDamage(
    DamageBranchContext& context, const PDamageLocals& locals,
    const ActiveDamageBranches& branches) {
  const CalcDamageUser& user = context.user;
  const CalcDamageMob& mob = context.mob;
  const CalcDamageAttack& attack = context.attack;
  const int32_t weapon_type = attack.weapon_type;
  const int32_t skill_id = context.skill.skill_id;
  double& damage = context.damage;

  const int32_t base_damage =
      Temporary(user, CharacterTemporaryStat::kSetBaseDamage);
  const int32_t life_tidal_extra =
      TemporaryExtra(user, CharacterTemporaryStat::kLifeTidal, 0);
  if (base_damage > 0) {
    damage = static_cast<double>(base_damage);
  } else if (life_tidal_extra > 0 &&
             Temporary(user, CharacterTemporaryStat::kLifeTidal) ==
                 kLifeTidalHpMode) {
    damage = static_cast<double>(
        CalcDamageByHP(life_tidal_extra, user, context.total_pad));
  } else {
    damage = static_cast<double>(CalcDamageByWT(
        weapon_type, user, context.total_pad, context.total_mad, skill_id));
  }
  context.skip_mastery_roll = false;
  branches.Run(DamageBranchStep::kPBaseDamage, context);
  if (context.line_done) {
    return true;
  }

  const int32_t spirit_guard =
      Temporary(user, CharacterTemporaryStat::kSetBaseDamageByBuff);
  damage = std::max(damage, static_cast<double>(spirit_guard));
  if (weapon_type == std::to_underlying(item::WeaponType::kWand) ||
      weapon_type == std::to_underlying(item::WeaponType::kStaff)) {
    damage = damage * kMagicWeaponPhysicalShare;
  }
  if ((weapon_type == std::to_underlying(item::WeaponType::kBow) ||
       weapon_type == std::to_underlying(item::WeaponType::kCrossbow)) &&
      !IsShootAction(attack.action) && !locals.is_except_bow_penalty &&
      !user.mechanic_vehicle && !locals.is_inflation_skill) {
    damage = damage * kBowMeleeShare;
  }
  if (locals.is_penalty_action) {
    damage = damage * kPenaltyActionShare;
  }
  const int32_t inflation = Temporary(user, CharacterTemporaryStat::kInflation);
  if (locals.is_inflation_skill && inflation > kInflationThreshold) {
    damage = static_cast<double>(inflation - kInflationThreshold) /
                 kInflationDivisor * kInflationScale * damage +
             damage;
  }
  if (!context.skip_mastery_roll) {
    damage =
        AdjustRandomDamage(damage, context.RandomAt(context.idx),
                           GetMasteryConstByWT(weapon_type), context.mastery);
    context.SkipRandom();
  }
  damage = damage +
           static_cast<double>(user.psd.pdam_r) * damage / util::kPercentDouble;
  if (mob.boss && !mob.party_bonus_mob && !mob.tower) {
    damage = damage + static_cast<double>(user.psd.bpdam_r) * damage /
                          util::kPercentDouble;
  }
  const int32_t level_damage = util::MulWrapped(
      util::MulWrapped(kLevelDamageScale, user.level), user.psd.lv2pdam_x);
  damage = static_cast<double>(level_damage) / util::kPercentDouble + damage;
  if (!attack.invincible && user.level < mob.level) {
    damage =
        (util::kPercentDouble - static_cast<double>(mob.level - user.level)) /
        util::kPercentDouble * damage;
  }

  context.element_add = locals.element_add;
  context.element_rate = 1.0;
  branches.RunSlice(locals.slices.element_before_reset, context);
  if (context.line_done) {
    return true;
  }
  context.element_reset = GetElemResetByInsight(user.insight);
  context.element_scale =
      mob.owned_element.value != 0
          ? ScaleOwnedElementModifier(user.character_id, user.party_id,
                                      mob.owned_element)
          : 0.0;
  branches.RunSlice(locals.slices.element_after_reset, context);
  if (context.line_done) {
    return true;
  }
  damage = ApplySkillElement(damage, locals.entry, context.skill.level, mob,
                             {.element_rate = context.element_rate,
                              .element_add = context.element_add,
                              .inc_max_damage = context.cap_base,
                              .element_scale = context.element_scale,
                              .element_reset = context.element_reset});
  if (locals.used_slot_again) {
    const double skipped = GetRand(context.RandomAt(context.line + context.idx),
                                   0.0, kSkippedRandomsMax);
    context.idx = context.idx + util::TruncateToInt32(skipped);
  }
  context.ignore_resist = mob.boss && locals.is_ignore_resist_job;

  context.skip_defense = false;
  branches.Run(DamageBranchStep::kPBeforeDefense, context);
  if (context.line_done) {
    return true;
  }
  if (!context.skip_defense) {
    const double defense_left =
        std::max(util::kPercentDouble - context.defense, 0.0);
    damage = defense_left / util::kPercentDouble * damage;
  }
  return false;
}

// ----- Skill damage and critical, 0xD32173 .. 0xD33406 -----

// PDamageForPvM 0xD3223A: with no SKILLENTRY nX is 0 and the code goes here
constexpr uint32_t kPNoSkillEntryResume = 0xD32305;
// PDamageForPvM 0xD32692: the boss nX and the RiseByToss add sit here
constexpr uint32_t kPBossSkillDamage = 0xD32692;
// PDamageForPvM 0xD3289C: the Enrage rate sits between two hooks
constexpr uint32_t kPEnrageDamage = 0xD3289C;
// PDamageForPvM 0xD32F3D: HardSkin zeroes a line that is not critical
constexpr int32_t kHardSkinLineDamage = 0;

// PDamageForPvM 0xD32173: nX of the used skill and its chain
[[nodiscard]] bool SetPhysicalSkillDamage(
    DamageBranchContext& context, const PDamageLocals& locals,
    const ActiveDamageBranches& branches) {
  if (locals.entry != nullptr) {
    context.skill_damage = locals.data.damage();
    branches.Run(DamageBranchStep::kPSkillDamage, context);
  } else {
    context.skill_damage = 0;
    branches.RunSlice(locals.slices.skill_damage_no_entry, context);
  }
  if (context.line_done) {
    return true;
  }
  if (!context.skip_skill_damage_chain) {
    if (locals.is_skill_cast_item_skill) {
      context.skill_damage = GetDamageParamForConsumeItemSkill(
          context.user.character_level, context.user.job);
    } else {
      branches.Run(DamageBranchStep::kPSkillDamageChain, context);
      if (context.line_done) {
        return true;
      }
    }
  }
  branches.RunSlice(locals.slices.skill_damage_bonus_before_boss, context);
  if (context.line_done) {
    return true;
  }
  const int32_t damage_to_boss =
      locals.entry != nullptr ? locals.data.damage_to_boss() : 0;
  if (context.mob.boss && damage_to_boss > 0) {
    context.skill_damage = damage_to_boss;
  }
  if (context.skill_damage > 0) {
    context.skill_damage = util::AddWrapped(
        context.skill_damage, context.MobStatusValue(MobStatFlag::kRiseByToss));
  }
  branches.RunSlice(locals.slices.skill_damage_bonus_after_boss, context);
  return context.line_done;
}

// PDamageForPvM 0xD32847: nX on the line, whose truncation the critical reads
[[nodiscard]] int32_t ApplyPhysicalSkillRate(DamageBranchContext& context) {
  if (context.skill_damage > 0) {
    context.damage = static_cast<double>(context.skill_damage) /
                     util::kPercentDouble * context.damage;
  }
  const int32_t line_damage = util::TruncateToInt32(context.damage);
  if (context.attack.shadow_partner) {
    context.shadow_damage[static_cast<size_t>(context.line)] = line_damage;
  }
  return line_damage;
}

// PDamageForPvM 0xD3289C, the Enrage rate
void ApplyPhysicalEnrage(DamageBranchContext& context) {
  const int32_t enrage =
      Temporary(context.user, CharacterTemporaryStat::kEnrage) /
      kEnrageRateScale;
  if (enrage > 0) {
    context.damage =
        static_cast<double>(util::AddWrapped(enrage, util::kPercent32)) /
        util::kPercentDouble * context.damage;
  }
}

// PDamageForPvM 0xD32944: the critical draw, a percent of the line after nX
void RollPhysicalCritical(DamageBranchContext& context,
                          const int32_t line_damage) {
  if (context.critical_max < context.critical_min) {
    std::swap(context.critical_min, context.critical_max);
  }
  bool critical = context.next_attack_critical;
  if (!critical && context.critical_rate > 0) {
    critical = static_cast<double>(context.critical_rate) >
               context.Roll(0.0, util::kPercentDouble);
  }
  if (!critical) {
    return;
  }
  const double percent =
      context.Roll(static_cast<double>(context.critical_min),
                   static_cast<double>(context.critical_max));
  context.out.critical[static_cast<size_t>(context.line)] = true;
  context.critical = true;
  context.damage = static_cast<double>(util::TruncateToInt32(percent)) /
                       util::kPercentDouble * static_cast<double>(line_damage) +
                   context.damage;
}

// PDamageForPvM 0xD32A63: the mob's PGuardUp
void ApplyPhysicalGuardUp(DamageBranchContext& context) {
  const int32_t guard_up = context.MobStatusValue(MobStatFlag::kPGuardUp);
  if (guard_up != 0) {
    context.damage =
        static_cast<double>(guard_up) * context.damage / util::kPercentDouble;
  }
}

// PDamageForPvM 0xD32DDB: the Additional mob kind rate and boss roll
void ApplyPhysicalAdditional(DamageBranchContext& context,
                             const PDamageLocals& locals) {
  const CalcDamageAdditional& additional = locals.extra.additional;
  const auto category = static_cast<size_t>(locals.extra.mob.category);
  const int32_t category_damage =
      category < additional.mob_category_damage.size()
          ? additional.mob_category_damage[category]
          : 0;
  context.damage =
      static_cast<double>(util::AddWrapped(category_damage, util::kPercent32)) /
      util::kPercentDouble * context.damage;
  if (context.mob.boss && !context.mob.party_bonus_mob &&
      static_cast<double>(additional.boss_rate) >
          context.Roll(0.0, util::kPercentDouble)) {
    const int32_t boss_damage =
        util::AddWrapped(additional.boss_damage, util::kPercent32);
    context.damage = static_cast<double>(boss_damage) / util::kPercentDouble *
                     context.damage;
  }
}

// PDamageForPvM 0xD32F48: Reincarnation, Parrotargetting and DojangBerserk
void ApplyPhysicalReincarnation(DamageBranchContext& context,
                                const PDamageLocals& locals) {
  const CalcDamageUser& user = context.user;
  if (user.reincarnation != 0) {
    context.damage =
        (static_cast<double>(user.reincarnation) + util::kPercentDouble) /
        util::kPercentDouble * context.damage;
  }
  const MDamageInput& extra = locals.extra;
  context.damage =
      ApplyGuidedBullet(user, extra, context.mob.mob_id, context.damage);
  const int32_t berserk =
      Temporary(user, CharacterTemporaryStat::kDojangBerserk);
  if (berserk != 0) {
    context.damage =
        static_cast<double>(berserk) * context.damage / util::kPercentDouble;
  }
}

// PDamageForPvM 0xD3300B: the ar01 PAD rate and CrossOverChain
void ApplyPhysicalAreaAndChain(DamageBranchContext& context) {
  const int32_t area_pad = context.attack.ar01_pad;
  if (area_pad != 0) {
    context.damage =
        static_cast<double>(util::AddWrapped(area_pad, util::kPercent32)) *
        context.damage / util::kPercentDouble;
  }
  const int32_t chain =
      Temporary(context.user, CharacterTemporaryStat::kCrossOverChain);
  if (chain != 0) {
    context.damage = context.damage + static_cast<double>(chain) *
                                          context.damage / util::kPercentDouble;
  }
}

// PDamageForPvM 0xD33205: instant, minion and sudden death
[[nodiscard]] bool ApplyPhysicalDeath(DamageBranchContext& context,
                                      const PDamageLocals& locals) {
  const CalcDamageMob& mob = context.mob;
  const double max_hp = static_cast<double>(mob.max_hp);
  if (!mob.boss && max_hp > context.damage && context.line == 0) {
    int32_t prop = 0;
    for (const AdditionalSkill& additional : locals.extra.additional.skills) {
      if (IsSkill(additional.skill_id, SkillId::kAdditionalInstantDeath)) {
        const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(
            SkillIdValue(SkillId::kAdditionalInstantDeath));
        if (entry != nullptr) {
          prop = util::AddWrapped(
              prop,
              DamageBranchContext::LevelData(entry, additional.level).prop());
        }
      }
    }
    context.instant_death_prop = prop;
    if (static_cast<double>(prop) > context.Roll(0.0, util::kPercentDouble)) {
      context.damage = max_hp;
    }
  }
  const int32_t minion_death_prop = context.user.psd.minion_death_prop;
  if (mob.minion && !mob.boss && context.line == 0 && minion_death_prop > 0 &&
      static_cast<double>(minion_death_prop) >
          context.Roll(0.0, util::kPercentDouble)) {
    context.EndLine(mob.max_hp);
    return true;
  }
  if (locals.sudden_death_r > 0.0 &&
      locals.sudden_death_r > context.Roll(0.0, util::kPercentDouble)) {
    context.EndLine(mob.max_hp);
    return true;
  }
  return false;
}

// PDamageForPvM 0xD32173 .. 0xD33404. True when the line is done
[[nodiscard]] bool ApplyPhysicalSkillAndCritical(
    DamageBranchContext& context, const PDamageLocals& locals,
    const ActiveDamageBranches& branches) {
  context.skip_skill_damage_chain = false;
  if (SetPhysicalSkillDamage(context, locals, branches)) {
    return true;
  }
  const int32_t line_damage = ApplyPhysicalSkillRate(context);
  branches.RunSlice(locals.slices.before_critical_pre_enrage, context);
  if (context.line_done) {
    return true;
  }
  ApplyPhysicalEnrage(context);
  branches.RunSlice(locals.slices.before_critical_post_enrage, context);
  if (context.line_done) {
    return true;
  }
  RollPhysicalCritical(context, line_damage);
  ApplyPhysicalGuardUp(context);
  branches.Run(DamageBranchStep::kPAfterCritical, context);
  if (context.line_done) {
    return true;
  }
  ApplyPhysicalAdditional(context, locals);
  branches.Run(DamageBranchStep::kPKeyDown, context);
  if (context.line_done) {
    return true;
  }
  if (context.MobStatusValue(MobStatFlag::kHardSkin) != 0 &&
      !context.out.critical[static_cast<size_t>(context.line)]) {
    context.EndLine(kHardSkinLineDamage);
    return true;
  }
  ApplyPhysicalReincarnation(context, locals);
  branches.Run(DamageBranchStep::kPAfterReincarnation, context);
  if (context.line_done) {
    return true;
  }
  ApplyPhysicalAreaAndChain(context);
  branches.Run(DamageBranchStep::kPBeforeInstantDeath, context);
  if (context.line_done) {
    return true;
  }
  return ApplyPhysicalDeath(context, locals);
}

// ----- Damage rate to the end, 0xD33406 .. 0xD3473E -----

// PDamageForPvM 0xD3354B, the set item, total and DamR rates
constexpr uint32_t kPSetItemRateAddress = 0xD3354B;
// PDamageForPvM 0xD33601, the ElementalCharge, Xenon and IndieDamR rates
constexpr uint32_t kPElementalChargeRateAddress = 0xD33601;
// PDamageForPvM 0xD336A9, the FinalAttackDamR rate
constexpr uint32_t kPFinalAttackRateAddress = 0xD336A9;
// PDamageForPvM 0xD33741, AddDamSkill2 and the owned mob status rates
constexpr uint32_t kPOwnedStatusRateAddress = 0xD33741;
// PDamageForPvM 0xD339C5, the AffinitySlug rate
constexpr uint32_t kPAffinitySlugRateAddress = 0xD339C5;
// PDamageForPvM 0xD33A8B, the EMC rate per target the attack left out
constexpr uint32_t kPEmcRateAddress = 0xD33A8B;
// PDamageForPvM 0xD3410E, the Fatality cap after the limit break
constexpr uint32_t kPFatalityCapAddress = 0xD3410E;

// PDamageForPvM v469 / nX, the damage rate of the line with its hooks
[[nodiscard]] int32_t GetPhysicalDamageRate(
    DamageBranchContext& context, const PDamageLocals& locals,
    const ActiveDamageBranches& branches) {
  const CalcDamageUser& user = context.user;
  const auto add = [&context](const int32_t value) {
    context.damage_rate = util::AddWrapped(context.damage_rate, value);
  };
  context.damage_rate = GetMobKindRate(context);
  branches.RunSlice(locals.slices.damage_rate_0, context);
  add(context.mob.set_item_damage_r);
  add(user.total_dam_r);
  add(user.psd.dip_r);
  const int32_t dam_r = Temporary(user, CharacterTemporaryStat::kDamR);
  if (dam_r > 0) {
    add(dam_r);
  }
  branches.RunSlice(locals.slices.damage_rate_1, context);
  const int32_t elemental_charge =
      Temporary(user, CharacterTemporaryStat::kElementalCharge);
  if (elemental_charge > 0) {
    add(elemental_charge);
  }
  if (job::IsJobBranch(user.job, Job::kResHybrid) ||
      user.job == JobId(Job::kResHybridJr)) {
    add(user.multilateral_damage_r);
  }
  add(Temporary(user, CharacterTemporaryStat::kIndieDamR));
  branches.RunSlice(locals.slices.damage_rate_2, context);
  if (locals.entry != nullptr &&
      locals.entry->skill_type() == kFinalAttackSkillType) {
    add(user.psd.final_attack_dam_r);
  }
  branches.RunSlice(locals.slices.damage_rate_3, context);
  const int32_t add_skill2 = context.MobStatusValue(MobStatFlag::kAddDamSkill2);
  if (add_skill2 > 0) {
    add(add_skill2);
  }
  add(GetOwnedStatusRate(context, MobStatFlag::kFatality));
  const CalcDamageMobStatus* charge =
      context.MobStatus(MobStatFlag::kDeadlyCharge);
  if (charge != nullptr && charge->value > 0 &&
      (charge->owner_character_id == user.character_id ||
       (user.party_id != 0 && charge->party_id == user.party_id))) {
    add(charge->value);
  }
  if (context.out.critical[static_cast<size_t>(context.line)]) {
    add(GetOwnedStatusRate(context, MobStatFlag::kIncizing));
  }
  branches.RunSlice(locals.slices.damage_rate_4, context);
  const int32_t affinity_slug =
      Temporary(user, CharacterTemporaryStat::kAffinitySlug);
  if (affinity_slug > 0) {
    add(affinity_slug);
  }
  branches.RunSlice(locals.slices.damage_rate_5, context);
  const int32_t emc_dam_r = user.psd.emc_dam_r;
  if (emc_dam_r > 0 && locals.entry != nullptr &&
      !context.UsedSkillIs(SkillId::kZeroJrShadowRain)) {
    const int32_t missing =
        util::SubWrapped(locals.data.mob_count(), context.attack.mob_count);
    if (missing > 0) {
      add(util::MulWrapped(missing, emc_dam_r));
    }
  }
  branches.RunSlice(locals.slices.damage_rate_6, context);
  branches.Run(DamageBranchStep::kPDamageRateBonus, context);
  return context.damage_rate;
}

// PDamageForPvM 0xD33D17: the rate and the reduce on the line. True when done
[[nodiscard]] bool ApplyPhysicalDamageRate(
    DamageBranchContext& context, const ActiveDamageBranches& branches) {
  context.damage = context.damage + static_cast<double>(context.damage_rate) *
                                        context.damage / util::kPercentDouble;
  if (context.mob.damage_reduce) {
    context.damage =
        context.damage - static_cast<double>(context.mob.damage_reduce_r) *
                             context.damage / util::kPercentDouble;
  }
  branches.Run(DamageBranchStep::kPAfterDamageRate, context);
  if (context.line_done) {
    return true;
  }
  ApplyStatToDamage(context);
  return false;
}

// PDamageForPvM 0xD340B9, the damage cap of the line (v607)
void SetPhysicalDamageCap(DamageBranchContext& context,
                          const PDamageLocals& locals,
                          const ActiveDamageBranches& branches) {
  context.cap = static_cast<double>(
      DamageBranchContext::DamageOver(locals.entry, locals.data));
  branches.RunSlice(locals.slices.cap_before_fatality, context);
  const CalcDamageMobStatus* fatality =
      context.MobStatus(MobStatFlag::kFatality);
  if (fatality != nullptr && fatality->value > 0 && fatality->damage_over > 0 &&
      static_cast<double>(fatality->damage_over) >= context.cap) {
    context.cap = static_cast<double>(fatality->damage_over);
  }
  branches.RunSlice(locals.slices.cap_after_fatality, context);
  context.cap = context.cap + static_cast<double>(context.cap_base);
}

// PDamageForPvM 0xD341D9, the mob zone rate of the line
void ApplyPhysicalMobZone(DamageBranchContext& context,
                          const PDamageLocals& locals) {
  const MDamageInput& extra = locals.extra;
  if (!extra.mob.has_mob_zone || extra.mob_zone <= 0) {
    return;
  }
  const bool zone_in =
      Temporary(context.user, CharacterTemporaryStat::kMobZoneState) > 0 &&
      extra.in_mob_zone_state;
  context.damage = static_cast<double>(zone_in ? extra.mob.mob_zone_in_rate
                                               : extra.mob.mob_zone_out_rate) *
                   context.damage / util::kPercentDouble;
}

// PDamageForPvM 0xD34293: whether the shadow copies this line
[[nodiscard]] bool IsShadowPartnerLine(const DamageBranchContext& context,
                                       const PDamageLocals& locals) {
  return Temporary(context.user, CharacterTemporaryStat::kShadowPartner) != 0 &&
         context.attack.shadow_partner && !locals.is_mirror_excepted &&
         context.line >= context.attack.attack_count;
}

// PDamageForPvM 0xD342EA: the shadow copies a line. False when it ends the line
[[nodiscard]] bool CopyShadowPartnerLine(DamageBranchContext& context,
                                         const ActiveDamageBranches& branches) {
  const int32_t source =
      util::SubWrapped(context.line, context.attack.attack_count);
  // A source outside the lines reads as a line that dealt nothing
  if (source < 0 || std::cmp_greater_equal(source, kMaxAttackHits)) {
    context.line_done = true;
    return false;
  }
  const int32_t source_damage = context.out.damage[static_cast<size_t>(source)];
  if (source_damage == 0) {
    context.line_done = true;
    return false;
  }
  context.shadow_partner_rate =
      DamageBranchContext::LevelData(context.shadow_partner_entry,
                                     context.shadow_partner_level)
          .x();
  branches.Run(DamageBranchStep::kPShadowPartner, context);
  if (context.line_done) {
    return false;
  }
  context.damage = static_cast<double>(context.shadow_partner_rate) /
                   util::kPercentDouble * static_cast<double>(source_damage);
  context.out.critical[static_cast<size_t>(context.line)] =
      context.out.critical[static_cast<size_t>(source)];
  context.apply_level_rate = false;
  return true;
}

// PDamageForPvM 0xD3410E to 0xD345E9: the cap, the field rates and the line
void FinishPhysicalLine(DamageBranchContext& context,
                        const PDamageLocals& locals,
                        const ActiveDamageBranches& branches) {
  const CalcDamageUser& user = context.user;
  const CalcDamageMob& mob = context.mob;
  SetPhysicalDamageCap(context, locals, branches);
  ApplyPhysicalMobZone(context, locals);
  context.apply_level_rate = true;
  if (IsShadowPartnerLine(context, locals)) {
    if (!CopyShadowPartnerLine(context, branches)) {
      return;
    }
  } else {
    context.damage = SetPierrotMobDamage(user, mob.template_id, context.damage);
  }
  branches.Run(DamageBranchStep::kPAfterPierrot, context);
  if (context.line_done) {
    return;
  }
  if (context.attack.soul_dungeon && locals.soul_rate > 0) {
    context.damage = static_cast<double>(locals.soul_rate) * context.damage /
                     util::kPercentDouble;
  }
  branches.Run(DamageBranchStep::kPAfterSoul, context);
  if (context.line_done) {
    return;
  }
  if (context.apply_level_rate) {
    context.damage =
        GetLevelDifferenceRate(util::SubWrapped(user.level, mob.level)) *
        context.damage;
  }
  if (Temporary(user, CharacterTemporaryStat::kHalfstatByDebuff) != 0) {
    context.damage = context.damage * kHalfstatShare;
  }
  double line =
      GetStarForceDamageRate(context.attack.star_force_class) * context.damage;
  line = line > kMinLineDamage ? line : kMinLineDamage;
  line = context.cap > line ? line : context.cap;
  int32_t value = util::TruncateToInt32(line);
  const int32_t unknown55 = context.MobStatusValue(MobStatFlag::kUnknown55);
  if (unknown55 != 0) {
    value = util::MulWrapped(unknown55, value) / -util::kPercent32;
  }
  context.out.damage[static_cast<size_t>(context.line)] = value;
  branches.Run(DamageBranchStep::kPLineEnd, context);
}

// PDamageForPvM 0xD30BA0 .. LABEL_355, one line of the loop over the lines
void RunPhysicalLine(DamageBranchContext& context, PDamageLocals& locals,
                     const ActiveDamageBranches& branches) {
  if (RunPhysicalLinePrefix(context, locals, branches) ||
      CalcPhysicalBaseDamage(context, locals, branches) ||
      ApplyPhysicalSkillAndCritical(context, locals, branches)) {
    return;
  }
  context.damage_rate = GetPhysicalDamageRate(context, locals, branches);
  if (context.line_done || ApplyPhysicalDamageRate(context, branches)) {
    return;
  }
  FinishPhysicalLine(context, locals, branches);
}

// PDamageForPvM 0xD31008: the job fixed damage, then bNextAttackCritical
void FinishPhysicalAttack(DamageBranchContext& context,
                          const ActiveDamageBranches& branches) {
  const CalcDamageMob& mob = context.mob;
  CalcDamageLines& out = context.out;
  if (mob.job_fixed_damage) {
    for (int32_t line = 0; line < context.lines; ++line) {
      out.damage[static_cast<size_t>(line)] = mob.job_fixed_damage_value;
    }
  }
  out.next_attack_critical = false;
  branches.Run(DamageBranchStep::kPFinish, context);
}

PDamageLineSlices MakePhysicalLineSlices(const ActiveDamageBranches& branches) {
  return {
      .after_hit_before_entry =
          branches.Slice(DamageBranchStep::kPAfterHit, kPDamageForPvMBegin,
                         kPAfterHitEntryAddress),
      .after_hit_with_entry =
          branches.Slice(DamageBranchStep::kPAfterHit, kPAfterHitEntryAddress,
                         kPDamageForPvMEnd),
      .element_before_reset =
          branches.Slice(DamageBranchStep::kPElement, kPDamageForPvMBegin,
                         kPElementResetAddress),
      .element_after_reset =
          branches.Slice(DamageBranchStep::kPElement, kPElementResetAddress,
                         kPDamageForPvMEnd),
      .skill_damage_no_entry =
          branches.Slice(DamageBranchStep::kPSkillDamage, kPNoSkillEntryResume,
                         kPDamageForPvMEnd),
      .skill_damage_bonus_before_boss =
          branches.Slice(DamageBranchStep::kPSkillDamageBonus,
                         kPDamageForPvMBegin, kPBossSkillDamage),
      .skill_damage_bonus_after_boss =
          branches.Slice(DamageBranchStep::kPSkillDamageBonus,
                         kPBossSkillDamage, kPDamageForPvMEnd),
      .before_critical_pre_enrage =
          branches.Slice(DamageBranchStep::kPBeforeCritical,
                         kPDamageForPvMBegin, kPEnrageDamage),
      .before_critical_post_enrage =
          branches.Slice(DamageBranchStep::kPBeforeCritical, kPEnrageDamage,
                         kPDamageForPvMEnd),
      .damage_rate_0 =
          branches.Slice(DamageBranchStep::kPDamageRate, kPDamageForPvMBegin,
                         kPSetItemRateAddress),
      .damage_rate_1 =
          branches.Slice(DamageBranchStep::kPDamageRate, kPSetItemRateAddress,
                         kPElementalChargeRateAddress),
      .damage_rate_2 = branches.Slice(DamageBranchStep::kPDamageRate,
                                      kPElementalChargeRateAddress,
                                      kPFinalAttackRateAddress),
      .damage_rate_3 =
          branches.Slice(DamageBranchStep::kPDamageRate,
                         kPFinalAttackRateAddress, kPOwnedStatusRateAddress),
      .damage_rate_4 =
          branches.Slice(DamageBranchStep::kPDamageRate,
                         kPOwnedStatusRateAddress, kPAffinitySlugRateAddress),
      .damage_rate_5 =
          branches.Slice(DamageBranchStep::kPDamageRate,
                         kPAffinitySlugRateAddress, kPEmcRateAddress),
      .damage_rate_6 = branches.Slice(DamageBranchStep::kPDamageRate,
                                      kPEmcRateAddress, kPDamageForPvMEnd),
      .cap_before_fatality = branches.Slice(
          DamageBranchStep::kPCap, kPDamageForPvMBegin, kPFatalityCapAddress),
      .cap_after_fatality = branches.Slice(
          DamageBranchStep::kPCap, kPFatalityCapAddress, kPDamageForPvMEnd),
  };
}

}  // namespace

void PDamageForPvM(const CalcDamageRandoms& randoms, const CalcDamageUser& user,
                   const CalcDamageSkill& skill, const CalcDamageMob& mob,
                   const CalcDamageAttack& attack, const MDamageInput& extra,
                   CalcDamageLines& out) {
  out = CalcDamageLines{};
  const bool has_cache = attack.branch_state != nullptr &&
                         attack.branch_state->cached_skill_id == skill.skill_id;
  const wz::SkillEntry* entry =
      has_cache ? attack.branch_state->cached_skill_entry
                : wz::SkillInfo::Get().GetSkill(skill.skill_id);
  DamageBranchContext context(randoms, user, skill, mob, attack, out);
  context.state = attack.branch_state;
  context.lines = attack.lines;
  context.attack_distance = attack.attack_distance;
  context.next_attack_critical = attack.next_attack_critical;
  int32_t element_boost = 0;
  if (entry != nullptr) {
    const auto element = static_cast<size_t>(entry->element());
    element_boost = element < extra.additional.elem_boost.size()
                        ? extra.additional.elem_boost[element]
                        : 0;
  }
  const DamageBranchSet& branch_set =
      has_cache && attack.branch_state->cached_branches != nullptr
          ? *attack.branch_state->cached_branches
          : FindDamageBranchSet(skill.skill_id);
  const ActiveDamageBranches branches(branch_set, user.job,
                                      user.temporary_stats);
  PDamageLocals locals{
      .extra = extra,
      .entry = entry,
      .data = DamageBranchContext::LevelData(entry, skill.level),
      .is_except_bow_penalty = IsExceptBowPenaltySkill(skill.skill_id),
      .is_inflation_skill = IsInflationSkill(skill.skill_id),
      .is_penalty_action =
          std::ranges::contains(kPenaltyActions, attack.action),
      .is_ignore_resist_job = IsIgnoreResistJob(user.job),
      .is_mirror_excepted = IsMirrorExceptedSkill(skill.skill_id),
      .is_skill_cast_item_skill = IsSkillCastItemSkill(skill.skill_id),
      .element_add = static_cast<double>(element_boost) / util::kPercentDouble,
      .slices = MakePhysicalLineSlices(branches)};
  SetUpPhysicalAttack(context, locals, branches);
  for (int32_t line = 0; line < context.lines; ++line) {
    const auto index = static_cast<size_t>(line);
    context.line = line;
    context.line_done = false;
    context.critical = false;
    out.damage[index] = 0;
    out.critical[index] = false;
    RunPhysicalLine(context, locals, branches);
  }
  FinishPhysicalAttack(context, branches);
}

void PDamageForPvM(const CalcDamageRandoms& randoms, const CalcDamageUser& user,
                   const CalcDamageSkill& skill, const CalcDamageMob& mob,
                   const CalcDamageAttack& attack, CalcDamageLines& out) {
  PDamageForPvM(randoms, user, skill, mob, attack, MDamageInput{}, out);
}

}  // namespace lonems::game::combat
