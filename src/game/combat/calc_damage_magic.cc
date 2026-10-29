#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>

#include "game/character/job.h"
#include "game/combat/calc_damage.h"
#include "game/combat/calc_damage_pvm.h"
#include "game/combat/damage_branch.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "util/numeric.h"
#include "wz/item_info.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {
namespace {

// LifeTidal n 1 adds its extra to the damage rate, 2 to the critical rate
constexpr int32_t kLifeTidalDamageMode = 1;
constexpr int32_t kLifeTidalCriticalMode = 2;
// MDamageForPvM caps the 2210013 ignore defense at this
constexpr int32_t kMaxIceIgnoreDefense = 100;
// MDamageForPvM dbl_1AEC280, the share of the rune line on a boss
constexpr double kRuneBossShare = 0.1;
// MDamageForPvM: the keydown rate is 10 plus 90 times the held share
constexpr int32_t kKeyDownBase = 10;
constexpr int32_t kKeyDownScale = 90;
// MDamageForPvM counts at most this many Burned stacks for 2121003
constexpr int32_t kMaxMystEruptionBurns = 5;
// MDamageForPvM: Larkness lines past the attack count deal this, or 100
constexpr int32_t kLarknessExtraLineRate = 50;
// MDamageForPvM larkness flags (the u8 its sender passes)
constexpr int32_t kLarknessFlagLines = 1;
constexpr int32_t kLarknessFlagMix = 2;
// The u16 job MDamageForPvM's Burning / Storm Magic switch reads
constexpr int32_t kJobMask = 0xFFFF;
// MDamageForPvM reads a Siphon Vitality reason in this range or 80001634
constexpr int32_t kBossPartyBuffFirst =
    SkillIdValue(SkillId::kCommonBossPartyBuff1535);
constexpr int32_t kBossPartyBuffLast =
    SkillIdValue(SkillId::kCommonBossPartyBuff1547);

// MDamageForPvM: the Speed status reasons that hold a mob in an ice block
constexpr std::array kIceBlockReasons = {
    SkillId::kWizardThunderColdColdBeam,
    SkillId::kWizardThunderColdChillingStep,
    SkillId::kMageThunderColdIceStrike,
    SkillId::kMageThunderColdGlacierChain,
    SkillId::kArchmageThunderColdBlizzard14,
    SkillId::kArchmageThunderColdBlizzard1007,
    SkillId::kArchmageThunderColdFrozenOrb,
    SkillId::kCommon2GunpowderBlossomIce,
    SkillId::kCommon2FrozenAdvent,
    SkillId::kUnknownCommon2Skill1091,
};

// The MDamageForPvM locals DamageBranchContext does not hold
struct MDamageLocals {
  const MDamageInput& magic;
  const wz::SkillEntry& entry;
  // GetLevelData(a16, a17), the used level
  wz::SkillLevelData data;
  // v347, a Phantom's stolen skill reads PDamR and Lv2PDamX
  bool stolen = false;
  // v353, get_amplification
  int32_t amplification = 0;
  // The critical damage the Evan passive and the Additional block add
  int32_t critical_damage_add = 0;
  // v329, the 2210013 ignore defense on a mob in an ice block
  int32_t magic_ignore_defense = 0;
  // v348, the 2220015 damage rate on a mob in an ice block
  int32_t ice_damage_r = 0;
  // v323, the skills MImmune and HardSkin never stop
  bool ignore_immune = false;
  // v340, the index of the last critical damage draw
  int32_t critical_roll_idx = 0;
  // v341, the index the line started at
  int32_t line_idx = 0;
  // v345, half the PSD sudden death rate on a plain mob
  double sudden_death_r = 0.0;
};

// MDamageForPvM up to the critical rate: the totals, the cap and the mastery
void SetUpMagicAttack(DamageBranchContext& context, MDamageLocals& locals) {
  const CalcDamageUser& user = context.user;
  const CalcDamageMob& mob = context.mob;
  locals.stolen = IsPhantomJob(user.job) && locals.magic.stolen_skill;
  if (!mob.boss && !mob.minion) {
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
  int32_t mastery = GetMagicMastery(user, context.attack.weapon_type);
  if (mastery == 0) {
    mastery = locals.data.mastery();
  }
  if (IsPhantomJob(user.job)) {
    mastery = user.skills != nullptr
                  ? GetWeaponMasteryForWT(*user.skills, user.job,
                                          context.attack.weapon_type, 0,
                                          context.skill.skill_id, false)
                  : 0;
  }
  context.mastery = mastery;
  locals.amplification = GetAmplification(user);
}

// MDamageForPvM: the critical rate (v333) and the critical damage max (v330)
void SetUpMagicCritical(DamageBranchContext& context, MDamageLocals& locals) {
  const CalcDamageUser& user = context.user;
  const CalcDamageAdditional& additional = locals.magic.additional;
  int32_t evan_rate = kBaseCriticalRate;
  int32_t evan_damage = 0;
  if (character::IsJobBranch(user.job, Job::kEvan) ||
      user.job == JobId(Job::kEvanJr)) {
    const LearnedSkill critical_magic =
        Learned(user, SkillId::kEvan6CriticalMagic);
    if (critical_magic.level > 0 && critical_magic.entry != nullptr) {
      const wz::SkillLevelData data = LearnedData(critical_magic);
      evan_rate = util::AddWrapped(data.prop(), kBaseCriticalRate);
      evan_damage = data.damage();
    }
  }
  const int32_t sharp_eyes =
      Temporary(user, CharacterTemporaryStat::kSharpEyes);
  const int32_t sharp_eyes_rate =
      ClampRate(sharp_eyes >> kCriticalPackRateShift);
  const int32_t sharp_eyes_max = sharp_eyes & kCriticalPackMaxMask;
  const int32_t indie_rate = util::AddWrapped(
      util::AddWrapped(sharp_eyes_rate,
                       Temporary(user, CharacterTemporaryStat::kIndieCr)),
      evan_rate);
  context.critical_max = util::AddWrapped(
      util::AddWrapped(Temporary(user, CharacterTemporaryStat::kIndieCrMax),
                       sharp_eyes_max),
      kBaseCriticalMax);
  const int32_t damage_add = util::AddWrapped(
      util::AddWrapped(
          ClampRate(Temporary(user, CharacterTemporaryStat::kEnrageCrDamMin)),
          Temporary(user, CharacterTemporaryStat::kUnknown47)),
      evan_damage);
  const int32_t min_add = util::AddWrapped(additional.critical_min, damage_add);
  locals.critical_damage_add = util::AddWrapped(
      util::MulWrapped(user.critical_damage, min_add) / kPercentRate, min_add);
  int32_t rate =
      util::AddWrapped(ClampRate(additional.critical_rate), indie_rate);
  for (const int32_t source :
       {user.critical_prob,
        Temporary(user, CharacterTemporaryStat::kCriticalBuff),
        Temporary(user, CharacterTemporaryStat::kEnrageCr), user.psd.cr,
        Temporary(user, CharacterTemporaryStat::kItemCritical),
        Temporary(user, CharacterTemporaryStat::kBattlePvPRevive)}) {
    rate = util::AddWrapped(ClampRate(source), rate);
  }
  if (Temporary(user, CharacterTemporaryStat::kLifeTidal) ==
      kLifeTidalCriticalMode) {
    rate = util::AddWrapped(
        rate,
        ClampRate(TemporaryExtra(user, CharacterTemporaryStat::kLifeTidal, 0)));
  }
  rate = util::AddWrapped(
      ClampRate(Temporary(user, CharacterTemporaryStat::kBattlePvPRevive)),
      rate);
  int32_t critical_rate = rate;
  if (context.skill.level > 0 &&
      IsAnySkill(context.skill.skill_id,
                 {SkillId::kCommon2GunpowderBlossomUltimateRange,
                  SkillId::kCommon2GunpowderBlossomMysteriousBurst})) {
    rate = ClampRate(locals.data.cr());
    critical_rate = rate;
  }
  if (Temporary(user, CharacterTemporaryStat::kJudgement) ==
      kJudgementCriticalMode) {
    rate = util::AddWrapped(
        rate,
        ClampRate(TemporaryExtra(user, CharacterTemporaryStat::kJudgement, 0)));
    critical_rate = rate;
  }
  if (Temporary(user, CharacterTemporaryStat::kFinalJudgement) ==
      kJudgementCriticalMode) {
    const LearnedSkill final_judgement =
        Learned(user, SkillId::kPhantom4FinalJudgmentDraw);
    if (final_judgement.level > 0 && final_judgement.entry != nullptr) {
      critical_rate =
          util::AddWrapped(ClampRate(LearnedData(final_judgement).v()), rate);
    }
  }
  const int32_t shift_ring =
      IndieValueOfReason(user, CharacterTemporaryStat::kIndieCr,
                         SkillIdValue(SkillId::kCommonCriticalShiftRing));
  if (shift_ring > 0) {
    critical_rate = shift_ring;
  }
  context.critical_rate = critical_rate;
}

// MDamageForPvM: a mob an ice skill froze (the Speed status ice count)
void ApplyIceBlock(DamageBranchContext& context, MDamageLocals& locals) {
  const CalcDamageUser& user = context.user;
  const int32_t freeze_count = locals.magic.mob.freeze_count;
  if (freeze_count <= 0 ||
      !std::ranges::contains(kIceBlockReasons,
                             context.MobStatusReason(MobStatFlag::kSpeed),
                             SkillIdValue) ||
      user.job < JobId(Job::kWizardThunderCold) ||
      user.job > JobId(Job::kArchmageThunderCold)) {
    return;
  }
  LearnedSkill frost = Learned(user, SkillId::kArchmageThunderColdFrostClutch);
  if (frost.level == 0 || frost.entry == nullptr) {
    frost = Learned(user, SkillId::kWizardThunderColdFreezingCrush);
  }
  if (frost.level > 0 && frost.entry != nullptr) {
    const wz::SkillLevelData data = LearnedData(frost);
    context.critical_max = AtLeastZero(util::AddWrapped(
        context.critical_max, util::MulWrapped(data.x(), freeze_count)));
    if (locals.entry.element() ==
        static_cast<int32_t>(SkillElement::kLightning)) {
      locals.ice_damage_r =
          AtLeastZero(util::MulWrapped(freeze_count, data.y()));
    }
  }
  const LearnedSkill shatter = Learned(user, SkillId::kMageThunderColdShatter);
  if (shatter.level > 0 && shatter.entry != nullptr) {
    const wz::SkillLevelData data = LearnedData(shatter);
    const double roll = GetRand(context.randoms[0], 0.0, kPercent);
    context.idx = 1;
    if (static_cast<double>(data.sub_prop()) > roll) {
      locals.magic_ignore_defense = std::min(
          util::MulWrapped(data.prop(), freeze_count), kMaxIceIgnoreDefense);
    }
  }
}

// MDamageForPvM LABEL_157: the critical damage, the defense and the soul rate
void FinishMagicSetup(DamageBranchContext& context, MDamageLocals& locals) {
  const CalcDamageUser& user = context.user;
  const CalcDamageMob& mob = context.mob;
  int32_t critical_max = util::AddWrapped(
      AtLeastZero(user.inc_critical_damage_max), context.critical_max);
  int32_t critical_min =
      user.inc_critical_damage_min <= 0
          ? kBaseCriticalMin
          : util::AddWrapped(user.inc_critical_damage_min, kBaseCriticalMin);
  const int32_t hit_critical = context.MobStatusValue(MobStatFlag::kHitCriDamR);
  if (hit_critical > 0) {
    critical_min = util::AddWrapped(critical_min, hit_critical);
    critical_max = util::AddWrapped(critical_max, hit_critical);
  }
  context.critical_max = util::AddWrapped(user.psd.cd_max, critical_max);
  context.critical_min = util::AddWrapped(
      util::AddWrapped(locals.critical_damage_add, user.psd.cd_min),
      critical_min);
  if (context.UsedSkillIs(SkillId::kLuminous4Ender) && !mob.boss) {
    context.lines = 1;
  }
  locals.ignore_immune =
      context.UsedSkillIsAny({SkillId::kArchmageFirePoisonInfernoAura,
                              SkillId::kArchmageFirePoisonMegiddoFlame,
                              SkillId::kArchmageFirePoisonMegiddoFlameDummy,
                              SkillId::kKanna4BlackheartedCurse});
  locals.critical_roll_idx = 0;
  const double charisma_ignore =
      std::min(GetCharismaIgnoreDefense(user.charisma), kPercent);
  context.defense =
      ApplyIgnoreMobDef(false, user, context.skill, mob, charisma_ignore, 0,
                        locals.magic_ignore_defense, 0);
  context.soul_damage_r = 0;
  const int32_t mob_job_category = locals.magic.mob.mob_job_category;
  if (context.attack.soul_dungeon && static_cast<uint32_t>(mob_job_category) <=
                                         static_cast<uint32_t>(kMaxSoulType)) {
    context.soul_damage_r =
        GetIncSoulDamage(GetJobCategory(user.job), mob_job_category);
  }
  context.critical_max = util::AddWrapped(
      context.critical_max,
      util::MulWrapped(context.critical_max,
                       Temporary(user, CharacterTemporaryStat::kIndieCrMaxR)) /
          kPercentRate);
}

constexpr int32_t kRandomCount = static_cast<int32_t>(kCalcDamageRandomCount);

// MDamageForPvM: a line before the formula. True once the line is done
[[nodiscard]] bool RunMagicLinePrefix(DamageBranchContext& context,
                                      const MDamageLocals& locals) {
  const CalcDamageUser& user = context.user;
  const CalcDamageMob& mob = context.mob;
  const CalcDamageAttack& attack = context.attack;
  const int32_t skill_id = context.skill.skill_id;
  if (context.UsedSkillIs(SkillId::kLuminous2BlindingPillar) ||
      context.MobStatusValue(MobStatFlag::kInvincible) != 0) {
    return true;
  }
  if (!locals.ignore_immune) {
    const bool immune =
        context.MobStatusValue(MobStatFlag::kMImmune) != 0 &&
        static_cast<int32_t>(context.RandomAt(context.idx) %
                             static_cast<uint32_t>(kPercentRate)) >
            Temporary(user, CharacterTemporaryStat::kRespectMImmune) &&
        Temporary(user, CharacterTemporaryStat::kIgnoreAllImmune) == 0;
    context.SkipRandom();
    if (immune) {
      context.EndLine(kImmuneLine);
      return true;
    }
  }
  if (Temporary(user, CharacterTemporaryStat::kSeal) != 0) {
    return true;
  }
  if (IsSkill(skill_id, SkillId::kCommonLiberateTheCollapsingRune1429)) {
    const int32_t line =
        mob.boss ? util::TruncateToInt32(static_cast<double>(mob.max_hp) *
                                         kRuneBossShare)
                 : mob.max_hp;
    context.EndLine(StarForceLine(attack, line));
    return true;
  }
  const int32_t hit =
      GetHitRate(context.total_acc, std::clamp(mob.eva, 0, kMaxMobEva),
                 GetModifiedLevel(user), mob.level, user.psd.ar,
                 Temporary(user, CharacterTemporaryStat::kACCR));
  if (static_cast<double>(hit) < context.Roll(kPercent, 0.0)) {
    return true;
  }
  if (context.UsedSkillIs(SkillId::kLuminous4Ender) && !mob.boss &&
      context.line == 0) {
    context.EndLine(StarForceLine(attack, mob.max_hp));
    return true;
  }
  const int32_t novice_root = util::MulWrapped(
      skill::kSkillsPerRoot, skill::GetNoviceSkillRoot(user.job));
  const int32_t fix_damage = locals.data.fix_damage();
  if (skill_id ==
          novice_root + SkillIdValue(SkillId::kNoviceVisitorMeleeAttack) ||
      skill_id ==
          novice_root + SkillIdValue(SkillId::kNoviceVisitorRangeAttack) ||
      IsSkill(skill_id, SkillId::kUnknownCommonSkill1209)) {
    context.EndLine(fix_damage);
    return true;
  }
  if (fix_damage != 0) {
    const int32_t line =
        attack.soul_dungeon && context.soul_damage_r > 0
            ? util::TruncateToInt32(static_cast<double>(fix_damage) *
                                    static_cast<double>(context.soul_damage_r) /
                                    kPercent)
            : fix_damage;
    context.EndLine(StarForceLine(attack, line));
    return true;
  }
  if (mob.fixed_damage != 0) {
    const int32_t line =
        GetFixedDamage(user, skill_id, context.skill.level, mob.fixed_damage,
                       context.RandomAt(context.idx), locals.magic.target_plus);
    context.SkipRandom();
    context.EndLine(StarForceLine(attack, line));
    return true;
  }
  return false;
}

// MDamageForPvM: the base damage of a line through the mob's defense
void CalcMagicBaseDamage(DamageBranchContext& context,
                         const MDamageLocals& locals) {
  const CalcDamageUser& user = context.user;
  const CalcDamageMob& mob = context.mob;
  const int32_t weapon_type = context.attack.weapon_type;
  const int32_t skill_id = context.skill.skill_id;
  if (IsKannaJob(user.job)) {
    const LearnedSkill blessing =
        Learned(user, SkillId::kKannaJrElementalBlessing);
    if (blessing.level > 0 && blessing.entry != nullptr) {
      const int32_t hp_per_mad = LearnedData(blessing).y();
      if (hp_per_mad != 0) {
        context.total_mad =
            util::AddWrapped(context.total_mad, user.basic_max_hp / hp_per_mad);
      }
    }
  }
  const int32_t base_damage =
      Temporary(user, CharacterTemporaryStat::kSetBaseDamage);
  double damage = base_damage > 0 ? static_cast<double>(base_damage)
                                  : static_cast<double>(CalcDamageByWT(
                                        weapon_type, user, context.total_pad,
                                        context.total_mad, skill_id));
  const int32_t spirit_guard =
      Temporary(user, CharacterTemporaryStat::kSpiritGuard);
  damage = std::max(damage, static_cast<double>(spirit_guard));
  damage =
      AdjustRandomDamage(damage, context.RandomAt(context.idx),
                         GetMasteryConstByWT(weapon_type), context.mastery);
  context.SkipRandom();
  const int32_t damage_r = locals.stolen ? user.psd.pdam_r : user.psd.mdam_r;
  damage = damage + static_cast<double>(damage_r) * damage / kPercent;
  const int32_t level_damage = util::MulWrapped(
      util::MulWrapped(kLevelDamageScale,
                       locals.stolen ? user.psd.lv2pdam_x : user.psd.lv2mdam_x),
      user.level);
  damage = static_cast<double>(level_damage) / kPercent + damage;
  const int32_t inflation =
      Temporary(user, CharacterTemporaryStat::kUnknown162);
  if (IsInflationSkill(skill_id) && inflation > kInflationThreshold) {
    damage = static_cast<double>(inflation - kInflationThreshold) /
                 kInflationDivisor * kInflationScale * damage +
             damage;
  }
  damage = damage * static_cast<double>(locals.amplification) / kPercent;
  const CalcDamageAdditional& additional = locals.magic.additional;
  const auto element = static_cast<size_t>(locals.entry.element());
  const int32_t element_boost = element < additional.elem_boost.size()
                                    ? additional.elem_boost[element]
                                    : 0;
  context.element_rate =
      1.0 - static_cast<double>(
                Temporary(user, CharacterTemporaryStat::kElementalReset)) /
                kPercent;
  context.element_add = static_cast<double>(element_boost) / kPercent;
  context.element_scale =
      mob.owned_element.value != 0
          ? ScaleOwnedElementModifier(user.character_id, user.party_id,
                                      mob.owned_element)
          : 0.0;
  context.element_reset = GetElemResetByInsight(user.insight);
  damage = ApplySkillElement(damage, &locals.entry, context.skill.level, mob,
                             {.element_rate = context.element_rate,
                              .element_add = context.element_add,
                              .inc_max_damage = context.cap_base,
                              .element_scale = context.element_scale,
                              .element_reset = context.element_reset});
  const double defense_left = std::max(kPercent - context.defense, 0.0);
  damage = damage * (defense_left / kPercent);
  const int32_t guard_up = context.MobStatusValue(MobStatFlag::kMGuardUp);
  if (guard_up != 0) {
    damage = damage * static_cast<double>(guard_up) / kPercent;
  }
  context.damage = damage;
}

// MDamageForPvM nX: the used skill's damage percent of the line
[[nodiscard]] int32_t GetMagicSkillDamage(const DamageBranchContext& context,
                                          const MDamageLocals& locals) {
  int32_t skill_damage = locals.data.damage();
  if (context.UsedSkillIs(SkillId::kArchmageThunderColdLightningOrb) &&
      context.attack.key_down != 0) {
    skill_damage = locals.data.x();
  }
  const int32_t boss_damage = locals.data.damage_to_boss();
  if (context.mob.boss && boss_damage > 0) {
    skill_damage = boss_damage;
  }
  if (IsFlameOrbAttackSkill(context.skill.skill_id)) {
    const LearnedSkill split =
        Learned(context.user, SkillId::kFlameWizard4OrbitalFlameSplitAttack);
    if (split.entry != nullptr && split.level > 0) {
      skill_damage = util::AddWrapped(skill_damage, LearnedData(split).x());
    }
  }
  return skill_damage;
}

// MDamageForPvM: the critical draw and the critical damage percent
void RollMagicCritical(DamageBranchContext& context, MDamageLocals& locals) {
  if (context.critical_max < context.critical_min) {
    std::swap(context.critical_min, context.critical_max);
  }
  bool critical = context.next_attack_critical;
  if (!critical && context.critical_rate > 0) {
    critical = static_cast<double>(context.critical_rate) >
               context.Roll(0.0, kPercent);
  }
  if (!critical) {
    return;
  }
  if ((context.idx - locals.critical_roll_idx) % kRandomCount == 0) {
    context.SkipRandom();
  }
  locals.critical_roll_idx = context.idx;
  const double percent =
      context.Roll(static_cast<double>(context.critical_min),
                   static_cast<double>(context.critical_max));
  context.critical = true;
  context.out.critical[static_cast<size_t>(context.line)] = true;
  context.damage = static_cast<double>(util::TruncateToInt32(percent)) /
                       kPercent * context.damage +
                   context.damage;
}

// MDamageForPvM after the critical: the mob's statuses, kind and keydown
void ApplyMagicMobBonus(DamageBranchContext& context,
                        const MDamageLocals& locals) {
  const CalcDamageUser& user = context.user;
  const MDamageMob& magic_mob = locals.magic.mob;
  const CalcDamageAdditional& additional = locals.magic.additional;
  double damage = context.damage;
  if (context.mob.total_dot_count != 0 || HasAbnormalStatus(context) ||
      magic_mob.freeze_count > 0) {
    LearnedSkill element_magic{};
    const int32_t job = user.job & kJobMask;
    if (job == JobId(Job::kMageFirePoison) ||
        job == JobId(Job::kArchmageFirePoison)) {
      element_magic = Learned(user, SkillId::kMageFirePoisonBurningMagic);
    } else if (job == JobId(Job::kMageThunderCold) ||
               job == JobId(Job::kArchmageThunderCold)) {
      element_magic = Learned(user, SkillId::kMageThunderColdStormMagic);
    }
    if (element_magic.entry != nullptr && element_magic.level > 0) {
      damage = damage + static_cast<double>(LearnedData(element_magic).z()) *
                            damage / kPercent;
    }
  }
  if (magic_mob.element_darkness_flag &&
      context.UsedSkillIs(SkillId::kFlameWizard4ToweringInferno) &&
      IsFlameWizardJob(user.job)) {
    damage = damage + static_cast<double>(locals.data.x()) * damage / kPercent;
  }
  const int32_t novice_root = util::MulWrapped(
      skill::kSkillsPerRoot, skill::GetNoviceSkillRoot(user.job));
  for (int32_t weakness = SkillIdValue(SkillId::kNovicePigWeakness);
       weakness <= SkillIdValue(SkillId::kNoviceSlimeWeakness); ++weakness) {
    const LearnedSkill learned = LearnedId(user, novice_root + weakness);
    if (learned.level > 0 && learned.entry != nullptr &&
        locals.magic.mob_id == learned.entry->mob_code()) {
      damage = static_cast<double>(LearnedData(learned).damage()) / kPercent *
               damage;
    }
  }
  const auto category = static_cast<size_t>(magic_mob.category);
  const int32_t category_damage =
      category < additional.mob_category_damage.size()
          ? additional.mob_category_damage[category]
          : 0;
  damage =
      static_cast<double>(util::AddWrapped(category_damage, kPercentRate)) /
      kPercent * damage;
  if (context.mob.boss && !context.mob.party_bonus_mob &&
      static_cast<double>(additional.boss_rate) > context.Roll(0.0, kPercent)) {
    damage = static_cast<double>(
                 util::AddWrapped(additional.boss_damage, kPercentRate)) /
             kPercent * damage;
  }
  const int32_t key_down = context.attack.key_down;
  if (key_down != 0) {
    const int32_t max_gauge_time =
        skill::GetMaxGaugeTime(context.skill.skill_id);
    if (max_gauge_time != 0) {
      const int32_t rate =
          util::MulWrapped(kKeyDownScale, key_down) / max_gauge_time +
          kKeyDownBase;
      damage = static_cast<double>(rate) / kPercent * damage;
    }
  }
  context.damage = damage;
}

// MDamageForPvM past the HardSkin gate: the weapon and the skill bonuses
void ApplyMagicLateBonus(DamageBranchContext& context,
                         const MDamageLocals& locals) {
  const CalcDamageUser& user = context.user;
  const MDamageInput& magic = locals.magic;
  double damage = context.damage;
  const LearnedSkill parrot = Learned(user, SkillId::kCaptainParrotargetting);
  if (parrot.level > 0 && parrot.entry != nullptr && magic.guided_bullet &&
      magic.guided_bullet_mob_id == magic.mob_id) {
    damage = static_cast<double>(
                 util::AddWrapped(LearnedData(parrot).x(), kPercentRate)) *
             damage / kPercent;
  }
  if (magic.weapon_item_id > 0) {
    damage = static_cast<double>(GetWeaponElementBoost(
                 magic.weapon_item_id, locals.entry.element())) /
             kPercent * damage;
  }
  if (Temporary(user, CharacterTemporaryStat::kDojangBerserk) != 0) {
    damage = damage + damage;
  }
  const int32_t weakness = context.MobStatusValue(MobStatFlag::kWeakness);
  if (weakness != 0) {
    damage = damage *
             static_cast<double>(util::AddWrapped(weakness, kPercentRate)) /
             kPercent;
  }
  const int32_t area_mad = context.attack.ar01_pad;
  if (area_mad != 0) {
    damage = damage *
             static_cast<double>(util::AddWrapped(area_mad, kPercentRate)) /
             kPercent;
  }
  const int32_t mob_count = context.attack.mob_count;
  if (context.UsedSkillIs(SkillId::kArchmageFirePoisonParalyze) &&
      mob_count > 1) {
    damage =
        static_cast<double>(util::SubWrapped(
            kPercentRate, util::MulWrapped(locals.data.x(), mob_count - 1))) *
        damage / kPercent;
  }
  const int32_t burned = context.mob.total_dot_count;
  if (context.UsedSkillIs(SkillId::kArchmageFirePoisonMystEruption) &&
      burned > 0) {
    damage = damage +
             static_cast<double>(locals.data.z()) * damage *
                 static_cast<double>(std::min(burned, kMaxMystEruptionBurns)) /
                 kPercent;
  }
  const int32_t dot = Temporary(user, CharacterTemporaryStat::kDotBasedBuff);
  if (dot > 0) {
    damage = static_cast<double>(util::AddWrapped(dot, kPercentRate)) * damage /
             kPercent;
  }
  if (user.job == JobId(Job::kFlameWizard4) &&
      context.UsedSkillIs(SkillId::kUnknownFlameWizard2Skill29)) {
    const LearnedSkill ignition =
        Learned(user, SkillId::kFlameWizard4IgnitionMassExplosion);
    if (ignition.entry != nullptr && ignition.level > 0) {
      damage = static_cast<double>(
                   util::AddWrapped(LearnedData(ignition).x(), kPercentRate)) *
               damage / kPercent;
    }
  }
  context.damage = damage;
}

// MDamageForPvM instant, minion and sudden death. True when the line is done
[[nodiscard]] bool ApplyMagicDeath(DamageBranchContext& context,
                                   const MDamageLocals& locals) {
  const CalcDamageMob& mob = context.mob;
  const double max_hp = static_cast<double>(mob.max_hp);
  if (!mob.boss && max_hp > context.damage && context.line == 0) {
    int32_t prop = 0;
    for (const AdditionalSkill& additional : locals.magic.additional.skills) {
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
    if (static_cast<double>(prop) > context.Roll(0.0, kPercent)) {
      context.damage = max_hp;
    }
  }
  const int32_t minion_death_prop = context.user.psd.minion_death_prop;
  if (mob.minion && !mob.boss && context.line == 0 && minion_death_prop > 0 &&
      static_cast<double>(minion_death_prop) > context.Roll(0.0, kPercent)) {
    context.EndLine(mob.max_hp);
    return true;
  }
  if (locals.sudden_death_r > 0.0 &&
      locals.sudden_death_r > context.Roll(0.0, kPercent)) {
    context.EndLine(mob.max_hp);
    return true;
  }
  return false;
}

// MDamageForPvM: the rates from the attacker's temporary stats and job
[[nodiscard]] int32_t GetMagicBuffRate(DamageBranchContext& context,
                                       const MDamageLocals& locals) {
  const CalcDamageUser& user = context.user;
  int32_t rate = 0;
  const auto add = [&rate](const int32_t value) {
    rate = util::AddWrapped(rate, value);
  };
  const int32_t dam_r = Temporary(user, CharacterTemporaryStat::kDamR);
  if (dam_r > 0) {
    add(dam_r);
  }
  const int32_t stack = Temporary(user, CharacterTemporaryStat::kStackBuff);
  if (stack > 0 && (character::IsJobBranch(user.job, Job::kLuminous) ||
                    user.job == JobId(Job::kLuminousJr))) {
    add(stack);
  }
  if (Temporary(user, CharacterTemporaryStat::kLifeTidal) ==
      kLifeTidalDamageMode) {
    add(TemporaryExtra(user, CharacterTemporaryStat::kLifeTidal, 0));
  }
  const int32_t enrage =
      Temporary(user, CharacterTemporaryStat::kEnrage) / kEnrageRateScale;
  if (enrage > 0) {
    add(enrage);
  }
  const int32_t trinity = Temporary(user, CharacterTemporaryStat::kTrinity);
  if (trinity > 0 &&
      context.UsedSkillIsAny({SkillId::kABurster4Trinity,
                              SkillId::kABurster4Trinity2Hits,
                              SkillId::kABurster4Trinity3Hits})) {
    add(trinity);
  }
  if (character::IsJobBranch(user.job, Job::kResHybrid) ||
      user.job == JobId(Job::kResHybridJr)) {
    add(user.multilateral_damage_r);
  }
  if (locals.ice_damage_r > 0) {
    add(locals.ice_damage_r);
  }
  const int32_t drain = Temporary(user, CharacterTemporaryStat::kUnknown329);
  if (drain > 0 &&
      IsSkill(TemporaryReason(user, CharacterTemporaryStat::kUnknown329),
              SkillId::kWizardFirePoisonElementalDrain)) {
    const LearnedSkill elemental_drain =
        Learned(user, SkillId::kWizardFirePoisonElementalDrain);
    if (elemental_drain.level > 0 && elemental_drain.entry != nullptr) {
      const LearnedSkill fervent =
          Learned(user, SkillId::kArchmageFirePoisonFerventDrain);
      int32_t per_stack = fervent.level > 0 && fervent.entry != nullptr
                              ? LearnedData(fervent).x()
                              : 0;
      if (per_stack <= 0) {
        per_stack = LearnedData(elemental_drain).x();
      }
      context.damage = static_cast<double>(util::MulWrapped(drain, per_stack)) /
                           kPercent * context.damage +
                       context.damage;
    }
  }
  return rate;
}

// MDamageForPvM: the rates from the mob's statuses after IndieDamR
[[nodiscard]] int32_t GetMagicMobStatusRate(DamageBranchContext& context,
                                            const MDamageLocals& locals) {
  const CalcDamageUser& user = context.user;
  const int32_t skill_id = context.skill.skill_id;
  int32_t rate = 0;
  const CalcDamageMobStatus* party =
      context.MobStatus(MobStatFlag::kAddDamParty);
  if (party != nullptr && party->value > 0 &&
      ((user.party_id != 0 && party->party_id == user.party_id) ||
       party->owner_character_id == user.character_id)) {
    rate = util::AddWrapped(
        rate, context.skill.level > 0 &&
                      IsSkill(skill_id, SkillId::kMercedes3GustDive)
                  ? locals.data.y()
                  : party->value);
  }
  const CalcDamageMobStatus* add_skill =
      context.MobStatus(MobStatFlag::kAddDamSkill);
  if (add_skill != nullptr && add_skill->value > 0 && skill_id != 0 &&
      add_skill->reason == skill_id) {
    rate = util::AddWrapped(rate, add_skill->value);
  }
  const int32_t add_skill2 = context.MobStatusValue(MobStatFlag::kAddDamSkill2);
  if (add_skill2 > 0) {
    rate = util::AddWrapped(rate, add_skill2);
  }
  const int32_t infinity = Temporary(user, CharacterTemporaryStat::kInfinity);
  if (infinity > 0) {
    context.damage = context.damage + static_cast<double>(infinity - 1) *
                                          context.damage / kPercent;
  }
  const int32_t arcane_aim =
      Temporary(user, CharacterTemporaryStat::kArcaneAim);
  if (arcane_aim != 0) {
    rate = util::AddWrapped(rate, arcane_aim);
  }
  if (user.job >= JobId(Job::kCleric) && user.job <= JobId(Job::kBishop)) {
    const LearnedSkill indignant =
        Learned(user, SkillId::kBishopRighteouslyIndignant);
    if (indignant.entry != nullptr && indignant.level > 0) {
      const int32_t vengeance =
          Temporary(user, CharacterTemporaryStat::kVengeanceOfAngel);
      if (vengeance > 0 && IsSkill(skill_id, SkillId::kBishopAngelRay)) {
        rate = util::AddWrapped(
            rate,
            DamageBranchContext::LevelData(indignant.entry, vengeance).x());
      } else if (vengeance == 0) {
        rate = util::AddWrapped(rate, LearnedData(indignant).z());
      }
    }
  }
  rate = util::AddWrapped(rate,
                          GetOwnedStatusRate(context, MobStatFlag::kFatality));
  const CalcDamageMobStatus* charge =
      context.MobStatus(MobStatFlag::kDeadlyCharge);
  if (charge != nullptr && charge->value > 0 &&
      (charge->owner_character_id == user.character_id ||
       (user.party_id != 0 && charge->party_id == user.party_id))) {
    rate = util::AddWrapped(rate, charge->value);
  }
  if (context.critical) {
    rate = util::AddWrapped(
        rate, GetOwnedStatusRate(context, MobStatFlag::kIncizing));
  }
  const int32_t siphon_reason =
      TemporaryReason(user, CharacterTemporaryStat::kSiphonVitality);
  if ((siphon_reason >= kBossPartyBuffFirst &&
       siphon_reason <= kBossPartyBuffLast) ||
      IsSkill(siphon_reason, SkillId::kCommonBossPartyBuff1634)) {
    const wz::SkillEntry* siphon = wz::SkillInfo::Get().GetSkill(siphon_reason);
    if (siphon != nullptr &&
        std::ranges::contains(siphon->target_mobs(), context.mob.template_id)) {
      rate = util::AddWrapped(
          rate, Temporary(user, CharacterTemporaryStat::kSiphonVitality));
    }
  }
  const int32_t mark = Temporary(user, CharacterTemporaryStat::kNightLordMark);
  if (mark != 0 &&
      context.UsedSkillIsAny({SkillId::kUnknownKannaJrSkill1185,
                              SkillId::kUnknownKannaSkill1006,
                              SkillId::kUnknownCommon2Skill1067})) {
    rate = util::AddWrapped(rate, mark);
  }
  return rate;
}

// MDamageForPvM v272, the damage rate of the line
[[nodiscard]] int32_t GetMagicDamageRate(DamageBranchContext& context,
                                         const MDamageLocals& locals) {
  const CalcDamageUser& user = context.user;
  int32_t rate = util::AddWrapped(
      util::AddWrapped(user.total_dam_r, user.psd.dip_r),
      util::AddWrapped(context.mob.set_item_damage_r, GetMobKindRate(context)));
  rate = util::AddWrapped(rate, GetMagicBuffRate(context, locals));
  rate = util::AddWrapped(Temporary(user, CharacterTemporaryStat::kIndieDamR),
                          rate);
  if (locals.entry.skill_type() == kFinalAttackSkillType) {
    rate = util::AddWrapped(rate, user.psd.final_attack_dam_r);
  }
  rate = util::AddWrapped(rate, GetMagicMobStatusRate(context, locals));
  return util::AddWrapped(
      GetKannaFanDamageRate(user, context.attack.weapon_type), rate);
}

// MDamageForPvM: the Larkness lines past the attack count
void ApplyMagicLarkness(DamageBranchContext& context,
                        const MDamageLocals& locals) {
  const int32_t reason =
      TemporaryReason(context.user, CharacterTemporaryStat::kLarkness);
  const int32_t flags = locals.magic.larkness_flags;
  if (!IsAnySkill(reason,
                  {SkillId::kLuminousJrSunfire, SkillId::kLuminousJrEclipse,
                   SkillId::kLuminousJrEquilibrium219,
                   SkillId::kLuminousJrEquilibrium220}) &&
      (flags & kLarknessFlagLines) == 0) {
    return;
  }
  const int32_t attack_lines =
      context.UsedSkillIs(SkillId::kLuminous2SylvanLance)
          ? locals.data.bullet_count()
          : locals.data.attack_count();
  if (context.line < attack_lines) {
    return;
  }
  int32_t rate = kLarknessExtraLineRate;
  if (IsLarknessMixSkill(context.skill.skill_id) &&
      (IsAnySkill(reason, {SkillId::kLuminousJrEquilibrium220,
                           SkillId::kLuminousJrEquilibrium219}) ||
       (flags & kLarknessFlagMix) != 0)) {
    rate = kPercentRate;
  }
  context.damage = static_cast<double>(rate) * context.damage / kPercent;
}

// MDamageForPvM v327, the damage cap of the line
[[nodiscard]] double GetMagicDamageCap(const DamageBranchContext& context,
                                       const MDamageLocals& locals) {
  double cap = GetLimitBreakDamageOver(
      context.user, context.skill.skill_id,
      static_cast<double>(
          DamageBranchContext::DamageOver(&locals.entry, locals.data)));
  const CalcDamageMobStatus* fatality =
      context.MobStatus(MobStatFlag::kFatality);
  if (fatality != nullptr && fatality->value > 0 && fatality->damage_over > 0 &&
      static_cast<double>(fatality->damage_over) >= cap) {
    cap = static_cast<double>(fatality->damage_over);
  }
  return cap + static_cast<double>(context.cap_base);
}

// MDamageForPvM after the damage rate: the cap, the field rates and the line
void FinishMagicLine(DamageBranchContext& context,
                     const MDamageLocals& locals) {
  const CalcDamageUser& user = context.user;
  const CalcDamageMob& mob = context.mob;
  const MDamageInput& magic = locals.magic;
  if (context.UsedSkillIs(SkillId::kEvan10DarkFog) ||
      context.skill.skill_id == kDarkShockSkillId) {
    context.damage =
        context.damage / static_cast<double>(std::max(context.lines, 1));
  }
  ApplyMagicLarkness(context, locals);
  ApplyStatToDamage(context);
  context.cap = GetMagicDamageCap(context, locals);
  double damage = context.damage;
  if (magic.mob.has_mob_zone && magic.mob_zone > 0) {
    const bool zone_in =
        Temporary(user, CharacterTemporaryStat::kMobZoneState) > 0 &&
        magic.in_mob_zone_state;
    damage = static_cast<double>(zone_in ? magic.mob.mob_zone_in_rate
                                         : magic.mob.mob_zone_out_rate) *
             damage / kPercent;
  }
  damage = SetPierrotMobDamage(user, mob.template_id, damage);
  if (context.attack.soul_dungeon && context.soul_damage_r > 0) {
    damage = damage * static_cast<double>(context.soul_damage_r) / kPercent;
  }
  damage =
      GetLevelDifferenceRate(util::SubWrapped(user.level, mob.level)) * damage;
  if (Temporary(user, CharacterTemporaryStat::kHalfstatByDebuff) != 0) {
    damage = damage * kHalfstatShare;
  }
  damage = GetStarForceDamageRate(context.attack.star_force_class) * damage;
  context.damage = damage;
  double line = damage <= kMinLineDamage ? kMinLineDamage : damage;
  if (character::IsJobBranch(user.job, Job::kBMage) &&
      context.UsedSkillIs(SkillId::kBMage3DarkShock20) &&
      context.MobStatusValue(MobStatFlag::kDarkLightning) <= 0 &&
      magic.mob.dark_lightning_owner_character_id != user.character_id) {
    line = kMinLineDamage;
  }
  line = std::min(line, context.cap);
  int32_t value = util::TruncateToInt32(line);
  if (context.UsedSkillIs(SkillId::kBeastTamer3DefensiveFormation) &&
      magic.mob.hp_tag_color != 0) {
    value = 0;
  }
  if ((context.idx - locals.line_idx) % kRandomCount == 0) {
    context.SkipRandom();
  }
  const int32_t unknown55 = context.MobStatusValue(MobStatFlag::kUnknown55);
  if (unknown55 != 0) {
    value = util::MulWrapped(unknown55, value) / -kPercentRate;
  }
  context.out.damage[static_cast<size_t>(context.line)] = value;
}

// MDamageForPvM, one line of the loop over a13
void RunMagicLine(DamageBranchContext& context, MDamageLocals& locals,
                  const DamageBranchSet& branches) {
  RunDamageBranches(branches, DamageBranchStep::kMLineBegin, context);
  if (context.line_done || RunMagicLinePrefix(context, locals)) {
    return;
  }
  CalcMagicBaseDamage(context, locals);
  context.skill_damage = GetMagicSkillDamage(context, locals);
  RunDamageBranches(branches, DamageBranchStep::kMSkillDamage, context);
  if (context.line_done) {
    return;
  }
  if (context.skill_damage > 0) {
    context.damage =
        static_cast<double>(context.skill_damage) / kPercent * context.damage;
  }
  RollMagicCritical(context, locals);
  RunDamageBranches(branches, DamageBranchStep::kMAfterCritical, context);
  if (context.line_done) {
    return;
  }
  ApplyMagicMobBonus(context, locals);
  if (context.MobStatusValue(MobStatFlag::kHardSkin) != 0 &&
      !context.critical && !locals.ignore_immune) {
    context.EndLine(0);
    return;
  }
  ApplyMagicLateBonus(context, locals);
  if (ApplyMagicDeath(context, locals)) {
    return;
  }
  context.damage_rate = GetMagicDamageRate(context, locals);
  RunDamageBranches(branches, DamageBranchStep::kMDamageRate, context);
  if (context.line_done) {
    return;
  }
  context.damage = context.damage + static_cast<double>(context.damage_rate) *
                                        context.damage / kPercent;
  if (context.mob.damage_reduce) {
    context.damage =
        context.damage - static_cast<double>(context.mob.damage_reduce_r) *
                             context.damage / kPercent;
  }
  RunDamageBranches(branches, DamageBranchStep::kMAfterDamageRate, context);
  if (context.line_done) {
    return;
  }
  FinishMagicLine(context, locals);
  RunDamageBranches(branches, DamageBranchStep::kMLineEnd, context);
}

}  // namespace

void MDamageForPvM(const CalcDamageRandoms& randoms, const CalcDamageUser& user,
                   const CalcDamageSkill& skill, const CalcDamageMob& mob,
                   const CalcDamageAttack& attack, const MDamageInput& magic,
                   CalcDamageLines& out) {
  out = CalcDamageLines{};
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill.skill_id);
  if (entry == nullptr) {
    return;
  }
  DamageBranchContext context(randoms, user, skill, mob, attack, out);
  context.state = attack.branch_state;
  context.lines = attack.lines;
  context.attack_distance = attack.attack_distance;
  context.next_attack_critical = attack.next_attack_critical;
  MDamageLocals locals{
      .magic = magic,
      .entry = *entry,
      .data = DamageBranchContext::LevelData(entry, skill.level)};
  const DamageBranchSet& branches = FindDamageBranchSet(skill.skill_id);
  SetUpMagicAttack(context, locals);
  RunDamageBranches(branches, DamageBranchStep::kMSetup, context);
  SetUpMagicCritical(context, locals);
  RunDamageBranches(branches, DamageBranchStep::kMCriticalSetup, context);
  RunDamageBranches(branches, DamageBranchStep::kMBeforeIceBlock, context);
  ApplyIceBlock(context, locals);
  RunDamageBranches(branches, DamageBranchStep::kMAfterIceBlock, context);
  FinishMagicSetup(context, locals);
  const int32_t lines =
      std::clamp(context.lines, 0, static_cast<int32_t>(kMaxAttackHits));
  for (int32_t line = 0; line < lines; ++line) {
    context.line = line;
    context.line_done = false;
    context.critical = false;
    locals.line_idx = context.idx;
    RunMagicLine(context, locals, branches);
  }
  if (mob.job_fixed_damage) {
    for (int32_t line = 0; line < lines; ++line) {
      out.damage[static_cast<size_t>(line)] = mob.job_fixed_damage_value;
    }
  }
  out.next_attack_critical = false;
  RunDamageBranches(branches, DamageBranchStep::kMFinish, context);
}

void MDamageForPvM(const CalcDamageRandoms& randoms, const CalcDamageUser& user,
                   const CalcDamageSkill& skill, const CalcDamageMob& mob,
                   const CalcDamageAttack& attack, CalcDamageLines& out) {
  MDamageForPvM(randoms, user, skill, mob, attack, MDamageInput{}, out);
}

}  // namespace lonems::game::combat
