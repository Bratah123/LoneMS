#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>

#include "game/character/job.h"
#include "game/combat/calc_damage.h"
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

using character::Job;
using character::JobId;
using mob::MobStatFlag;
using skill::SkillId;
using skill::SkillIdValue;
using stat::CharacterTemporaryStat;

// dbl_1AC7C30, the percent every rate of the formula divides by
constexpr double kPercent = 100.0;
constexpr int32_t kPercentRate = 100;

// get_max_mob_count 0xCC8CB0 never names more targets than this
constexpr int32_t kMaxMobCount = 15;
// GetFixedDamage 0xD0ACE0 counts a storm arrow skill as this many lines
constexpr int32_t kStormArrowLines = 6;
// GetFixedDamage 0xD0ACE0 v19, the rate of each sub_D03630 job level
constexpr std::array<int32_t, 5> kFixedDamageJobRate = {0, 100, 100, 150, 200};
// GetFixedDamage 0xD0ACE0 v20, the share of each target count (index 1..19)
constexpr std::array<int32_t, 20> kFixedDamageMobCountRate = {
    30, 20, 20, 15, 15, 15, 12, 12, 12, 12,
    10, 10, 10, 10, 10, 10, 10, 10, 10, 10};
// GetFixedDamage 0xD0ACE0 rolls the fixed damage in [80, 100] percent
constexpr double kFixedDamageRollMin = 80.0;
// GetFixedDamage 0xD0ACE0 dbl_1AC7890, the rounding before the roll
constexpr double kFixedDamageRound = 0.5;
// sub_D03630 0xD03630 caps the job level at this
constexpr int32_t kMaxFixedDamageJobLevel = 4;
// get_job_category 0x5807A0: job % 1000 / 100, Luminous 2 and Xenon 4
constexpr int32_t kJobCategoryModulo = 1000;
constexpr int32_t kJobsPerBranch = 100;
constexpr int32_t kLuminousJobCategory = 2;
constexpr int32_t kResHybridJobCategory = 4;

// SKILLENTRY +36, the Skill.wz elemAttr letter P I F L S H as a number
enum class SkillElement : int32_t {
  kPhysical = 0,
  kIce = 1,
  kFire = 2,
  kLightning = 3,
  kPoison = 4,
  kHoly = 5,
};

// get_amplification 0xCDF5B0 gives 22150000 to Evan jobs 2215 and up
constexpr int32_t kEvanAmplificationJobOffset = 5;
// Snapfreeze Shot, in String.wz only, whose x sub_D03DE0 reads
constexpr int32_t kSnapfreezeShotSkillId = 3211003;
// Dark Shock, in String.wz only, split over its lines like 22181002
constexpr int32_t kDarkShockSkillId = 32111003;

// is_pierrot_mob 0xAF0770
constexpr std::array<int32_t, 4> kPierrotMobs = {8900001, 8900002, 8900101,
                                                 8900102};
// is_match_pirrot_debuff 0xAF0810: the Pierrots each CapDebuff reason matches
constexpr std::array<int32_t, 2> kPierrotDebuff190Mobs = {8900002, 8900102};
constexpr std::array<int32_t, 2> kPierrotDebuff189Mobs = {8900001, 8900101};
constexpr int32_t kPierrotDebuff190 = 190;
constexpr int32_t kPierrotDebuff189 = 189;
// SetPierrotMobDamage 0xD06860 reads the low u16 of the CapDebuff reason
constexpr int32_t kPierrotReasonMask = 0xFFFF;
// SetPierrotMobDamage 0xD06860 dbl_1AEE508, the rate of a matching debuff
constexpr double kPierrotMatchRate = 50.0;

// is_larkness_mix_skill 0xC6DFF0: the hundreds digit of the id is 3
constexpr int32_t kLarknessMixDigitDivisor = 100;
constexpr int32_t kLarknessMixDigitModulo = 10;
constexpr int32_t kLarknessMixDigit = 3;

// get_modifed_level 0xD059C0 reads CharacterData +30 as a u8
constexpr int32_t kLevelMask = 0xFF;
// get_modifed_level 0xD059C0 adds this while the Empress's Prayer is on
constexpr int32_t kEmpressPrayerLevel = 40;

// get_soul_dungeon_job_correlation 0xAF08E0 results
constexpr int32_t kSoulNeutral = 0;
constexpr int32_t kSoulStrong = 1;
constexpr int32_t kSoulWeak = 2;
// get_inc_soul_damage 0xAF0960, the percent of each correlation
constexpr int32_t kSoulStrongDamage = 200;
constexpr int32_t kSoulWeakDamage = 30;
// MDamageForPvM reads CMobTemplate +804 only up to this soul type
constexpr int32_t kMaxSoulType = 4;

struct SoulCorrelation {
  int32_t category = 0;
  int32_t strong_type = 0;
  int32_t weak_type = 0;
};
// get_soul_dungeon_job_correlation 0xAF08E0, one row per job category
constexpr std::array<SoulCorrelation, 5> kSoulCorrelations = {{
    {.category = 1, .strong_type = 3, .weak_type = 1},
    {.category = 2, .strong_type = 0, .weak_type = 4},
    {.category = 3, .strong_type = 4, .weak_type = 3},
    {.category = 4, .strong_type = 2, .weak_type = 0},
    {.category = 5, .strong_type = 1, .weak_type = 2},
}};

// is_storm_arrow_skill 0xD028F0, sorted
constexpr std::array kStormArrowSkills = {
    SkillId::kDragonKnightLaManchaSpear,
    SkillId::kArchmageThunderColdLightningOrb,
    SkillId::kHunterCoveringFire,
    SkillId::kRangerArrowPlatter,
    SkillId::kBowMasterHurricane1020,
    SkillId::kJettBlasterBarrage,
    SkillId::kJettTutorialSkill1010,
    SkillId::kCaptainRapidFire,
    SkillId::kCaptainBroadside,
    SkillId::kJett2VoltBarrage,
    SkillId::kJett3FallingStars,
    SkillId::kJett4StarforceSalvo,
    SkillId::kJett4BackupBeatdown,
    SkillId::kFlameWizard4DragonBlaze1054,
    SkillId::kWindBreaker3SentientArrow,
    SkillId::kWindBreaker4SongOfHeaven,
    SkillId::kWindBreaker4SpiralingVortex1009,
    SkillId::kLuminousJrSpectralLight,
    SkillId::kMercedes4IshtarRing,
    SkillId::kPhantom4MilleAiguilles,
    SkillId::kPhantom4Tempest,
    SkillId::kHidden3SpiritFrenzy,
    SkillId::kHidden4SpiritIncarnation,
    SkillId::kLuminous2PressureVoid,
    SkillId::kLuminous3SpectralLight,
    SkillId::kResHybridJrBeamDance,
    SkillId::kDSlayerGrimScythe,
    SkillId::kDSlayer2SoulEater,
    SkillId::kDSlayer3CarrionBreath,
    SkillId::kDAvenger3VitalityVeil,
    SkillId::kBMage4TwisterSpin,
    SkillId::kWildHunter4WildArrowBlast1009,
    SkillId::kWildHunter4WildArrowBlast1114,
    SkillId::kWildHunter4WildArrowBlast1214,
    SkillId::kMechanic4HeavySalvoPlus,
    SkillId::kResHybrid2IonThrust,
    SkillId::kResHybrid3Triangulation,
    SkillId::kResHybrid4BeamDance,
    SkillId::kABursterJrSoulBuster,
    SkillId::kUnknownABurster2Skill1006,
    SkillId::kABurster4SoulResonance,
    SkillId::kCommonAirshipLv1,
    SkillId::kUnknownCommonSkill1629,
    SkillId::kEventFlyingBattleChairMount,
    SkillId::kZero3WheelWind,
    SkillId::kZero3AdvancedWheelWind,
    SkillId::kBeastTamerFishySlap,
    SkillId::kBeastTamer3FormationAttack,
    SkillId::kBeastTamer3TornadoFlight,
};
static_assert(std::ranges::is_sorted(kStormArrowSkills, {}, SkillIdValue));

[[nodiscard]] bool IsSkill(const int32_t skill_id, const SkillId id) {
  return skill_id == SkillIdValue(id);
}

[[nodiscard]] bool IsAnySkill(const int32_t skill_id,
                              const std::initializer_list<SkillId> ids) {
  return std::ranges::any_of(
      ids, [skill_id](const SkillId id) { return IsSkill(skill_id, id); });
}

// is_storm_arrow_skill 0xD028F0
[[nodiscard]] bool IsStormArrowSkill(const int32_t skill_id) {
  return std::ranges::binary_search(kStormArrowSkills, skill_id, {},
                                    SkillIdValue);
}

// The 0..100 clamp MDamageForPvM gives every critical rate source
[[nodiscard]] int32_t ClampRate(const int32_t value) {
  return value <= 0 ? 0 : std::min(value, kPercentRate);
}

[[nodiscard]] int32_t AtLeastZero(const int32_t value) {
  return value <= 0 ? 0 : value;
}

[[nodiscard]] int32_t Temporary(const CalcDamageUser& user,
                                const CharacterTemporaryStat stat) {
  return user.temporary_stats != nullptr ? user.temporary_stats->GetValue(stat)
                                         : 0;
}

[[nodiscard]] int32_t TemporaryReason(const CalcDamageUser& user,
                                      const CharacterTemporaryStat stat) {
  return user.temporary_stats != nullptr ? user.temporary_stats->GetReason(stat)
                                         : 0;
}

[[nodiscard]] int32_t TemporaryExtra(const CalcDamageUser& user,
                                     const CharacterTemporaryStat stat,
                                     const size_t index) {
  return user.temporary_stats != nullptr
             ? user.temporary_stats->GetExtra(stat, index)
             : 0;
}

// sub_D07DF0 / sub_D06A00: the n of an indie stat's entry with one reason
[[nodiscard]] int32_t IndieValueOfReason(const CalcDamageUser& user,
                                         const CharacterTemporaryStat stat,
                                         const int32_t reason) {
  if (user.temporary_stats == nullptr) {
    return 0;
  }
  for (const stat::TemporaryStatEntry& entry :
       user.temporary_stats->entries()) {
    if (entry.stat == stat && entry.reason == reason) {
      return entry.value;
    }
  }
  return 0;
}

// CSkillInfo::GetSkillLevel 0xCDA730 on the attacker
[[nodiscard]] LearnedSkill Learned(const CalcDamageUser& user,
                                   const SkillId id) {
  return user.skills != nullptr ? user.skills->GetSkill(SkillIdValue(id))
                                : LearnedSkill{};
}

[[nodiscard]] LearnedSkill LearnedId(const CalcDamageUser& user,
                                     const int32_t skill_id) {
  return user.skills != nullptr ? user.skills->GetSkill(skill_id)
                                : LearnedSkill{};
}

// GetLevelData on a learned skill, which is only read when it is learned
[[nodiscard]] wz::SkillLevelData LearnedData(const LearnedSkill& skill) {
  return DamageBranchContext::LevelData(skill.entry, skill.level);
}

// is_flamewizard_job 0x89BB40
[[nodiscard]] bool IsFlameWizardJob(const int32_t job) {
  return job == JobId(Job::kFlameWizard) || job == JobId(Job::kFlameWizard2) ||
         job == JobId(Job::kFlameWizard3) || job == JobId(Job::kFlameWizard4);
}

[[nodiscard]] bool IsKannaJob(const int32_t job) {
  return character::IsJobBranch(job, Job::kKanna) ||
         job == JobId(Job::kKannaJr);
}

[[nodiscard]] bool IsPhantomJob(const int32_t job) {
  return character::IsJobBranch(job, Job::kPhantom) ||
         job == JobId(Job::kPhantomJr);
}

// get_job_level_detail 0x63DD40
[[nodiscard]] int32_t GetJobLevelDetail(const int32_t job) {
  if (character::IsBeginnerJob(job) || job % 100 == 0 ||
      job == JobId(Job::kCannonShooter) || job == JobId(Job::kDAvenger) ||
      job == JobId(Job::kJett)) {
    return 1;
  }
  const int32_t detail = (job % 10) + 2;
  if (character::IsDualJob(job)) {
    if (detail < 2) {
      return 0;
    }
    if (detail <= 6) {
      return detail;
    }
  }
  if (detail >= 2 &&
      (detail <= 4 || (detail <= 10 && character::IsEvanJob(job)))) {
    return detail;
  }
  return 0;
}

// sub_D03630, the job level GetFixedDamage rates a skill root by
[[nodiscard]] int32_t GetFixedDamageJobLevel(const int32_t root) {
  int32_t detail = GetJobLevelDetail(root);
  if (character::IsJobLine(root, Job::kDual1)) {
    detail = detail < 6 ? 3 : (root / 10) - 39;
  } else if (character::IsJobBranch(root, Job::kEvan) ||
             root == JobId(Job::kEvanJr)) {
    if (detail >= 9) {
      detail = 4;
    } else if (detail >= 6) {
      detail = 3;
    } else if (detail >= 2) {
      detail = 2;
    } else {
      return 1;
    }
  } else if (detail <= 1) {
    return 1;
  }
  return std::min(detail, kMaxFixedDamageJobLevel);
}

// get_job_category 0x5807A0
[[nodiscard]] int32_t GetJobCategory(const int32_t job) {
  if (character::IsJobBranch(job, Job::kLuminous)) {
    return kLuminousJobCategory;
  }
  if (character::IsJobBranch(job, Job::kResHybrid)) {
    return kResHybridJobCategory;
  }
  return job % kJobCategoryModulo / kJobsPerBranch;
}

// get_max_mob_count 0xCC8CB0 outside PvP
[[nodiscard]] int32_t GetMaxMobCount(const wz::SkillEntry& entry,
                                     const int32_t level,
                                     const int32_t target_plus) {
  const int32_t mob_count =
      DamageBranchContext::LevelData(&entry, level).mob_count();
  const int32_t skill_id = entry.skill_id();
  if (IsAnySkill(skill_id,
                 {SkillId::kKanna4VanquisherCharm, SkillId::kHayato4Shinsoku,
                  SkillId::kJett4SingularityShock})) {
    if (mob_count < 1) {
      return std::min(mob_count, kMaxMobCount);
    }
    return std::min(util::AddWrapped(target_plus, mob_count), kMaxMobCount);
  }
  if (mob_count > 1 ||
      (IsSkill(skill_id, SkillId::kBowMasterHurricane1020) && mob_count > 0)) {
    return std::min(util::AddWrapped(target_plus, mob_count), kMaxMobCount);
  }
  return std::min(mob_count, kMaxMobCount);
}

// CalcDamage::GetFixedDamage 0xD0ACE0: the line a fixed damage mob takes
[[nodiscard]] int32_t GetFixedDamage(const CalcDamageUser& user,
                                     const int32_t skill_id,
                                     const int32_t level,
                                     const int32_t fixed_damage,
                                     const uint32_t random,
                                     const int32_t target_plus) {
  if (fixed_damage == 0) {
    return 0;
  }
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
  int32_t mob_count = 1;
  int32_t attack_count = 1;
  if (entry != nullptr) {
    mob_count = GetMaxMobCount(*entry, level, target_plus);
    attack_count = DamageBranchContext::LevelData(entry, level).attack_count();
  }
  if (IsStormArrowSkill(skill_id)) {
    attack_count = kStormArrowLines;
  }
  const int32_t job_rate = kFixedDamageJobRate[static_cast<size_t>(
      GetFixedDamageJobLevel(skill::GetSkillRoot(skill_id)))];
  const size_t index = mob_count <= 1
                           ? 1
                           : std::min(static_cast<size_t>(mob_count),
                                      kFixedDamageMobCountRate.size() - 1);
  const int32_t mob_count_rate = kFixedDamageMobCountRate[index];
  const int32_t indie = util::AddWrapped(
      Temporary(user, CharacterTemporaryStat::kIndieFixedDamageR),
      kPercentRate);
  attack_count = std::max(attack_count, 1);
  const int32_t roll =
      util::TruncateToInt32(GetRand(random, kFixedDamageRollMin, kPercent));
  const int32_t share = util::TruncateToInt32(
      (static_cast<double>(mob_count_rate) +
       static_cast<double>(fixed_damage)) /
          static_cast<double>(attack_count) * static_cast<double>(job_rate) /
          kPercent * static_cast<double>(indie) / kPercent +
      kFixedDamageRound);
  return util::MulWrapped(roll, share) / kPercentRate;
}

// get_mastery_from_skill 0xCDD8E0
[[nodiscard]] int32_t GetMasteryFromSkill(const CalcDamageUser& user,
                                          const SkillId id) {
  const LearnedSkill learned = Learned(user, id);
  if (learned.level == 0 || learned.entry == nullptr) {
    return 0;
  }
  return LearnedData(learned).mastery();
}

// The upgrade's mastery when it has one, else the base skill's
[[nodiscard]] int32_t GetUpgradedMastery(const CalcDamageUser& user,
                                         const SkillId base,
                                         const SkillId upgrade) {
  const int32_t base_mastery = GetMasteryFromSkill(user, base);
  const int32_t upgraded = GetMasteryFromSkill(user, upgrade);
  return upgraded != 0 ? upgraded : base_mastery;
}

// sub_CDE680 with no out value, the magic mastery passive of the job
[[nodiscard]] int32_t GetMagicMastery(const CalcDamageUser& user,
                                      const int32_t weapon_type) {
  const int32_t job = user.job;
  if (IsKannaJob(job)) {
    if (weapon_type != static_cast<int32_t>(item::WeaponType::kFan)) {
      return 0;
    }
    const int32_t mana_font =
        GetMasteryFromSkill(user, SkillId::kKannaJrManaFont);
    if (mana_font == 0) {
      return 0;
    }
    const int32_t kasen = GetMasteryFromSkill(user, SkillId::kKanna4Kasen);
    return kasen != 0 ? kasen : mana_font;
  }
  if (character::IsJobLine(job, Job::kEvan) ||
      character::IsJobLine(job, Job::kEvan2)) {
    return GetUpgradedMastery(user, SkillId::kEvan4SpellMastery,
                              SkillId::kEvan9MagicMastery);
  }
  if (character::IsJobLine(job, Job::kLuminous) ||
      character::IsJobLine(job, Job::kLuminous2)) {
    return GetUpgradedMastery(user, SkillId::kLuminous2SpellMastery,
                              SkillId::kLuminous4MagicMastery);
  }
  if (character::IsJobLine(job, Job::kBMage) ||
      character::IsJobLine(job, Job::kBMage2)) {
    return GetUpgradedMastery(user, SkillId::kBMage2StaffMastery,
                              SkillId::kBMage4StaffExpert);
  }
  if (character::IsJobLine(job, Job::kFlameWizard) ||
      character::IsJobLine(job, Job::kFlameWizard2)) {
    return GetUpgradedMastery(user, SkillId::kFlameWizard2SpellControl,
                              SkillId::kFlameWizard4PureMagic);
  }
  if (character::IsJobLine(job, Job::kWizardFirePoison)) {
    const int32_t base =
        GetMasteryFromSkill(user, SkillId::kWizardFirePoisonSpellMastery);
    const int32_t ifrit =
        GetMasteryFromSkill(user, SkillId::kArchmageFirePoisonIfrit);
    return ifrit <= 0 ? base : ifrit;
  }
  if (character::IsJobLine(job, Job::kWizardThunderCold)) {
    const int32_t base =
        GetMasteryFromSkill(user, SkillId::kWizardThunderColdSpellMastery);
    const int32_t elquines =
        GetMasteryFromSkill(user, SkillId::kArchmageThunderColdElquines);
    return elquines <= 0 ? base : elquines;
  }
  if (character::IsJobLine(job, Job::kCleric)) {
    return GetUpgradedMastery(user, SkillId::kClericSpellMastery,
                              SkillId::kPriestHolyFocus);
  }
  if (character::IsBeastTamerJob(job)) {
    return GetMasteryFromSkill(user, SkillId::kBeastTamerJrBeastScepterMastery);
  }
  return 0;
}

// get_amplification 0xCDF5B0 with no skill: the y of the job's amplification
[[nodiscard]] int32_t GetAmplification(const CalcDamageUser& user) {
  std::optional<wz::SkillLevelData> data;
  if (skill::CheckSkillRoot(
          user.job, SkillIdValue(SkillId::kFlameWizard3LiberatedMagic))) {
    const LearnedSkill liberated =
        Learned(user, SkillId::kFlameWizard3LiberatedMagic);
    if (liberated.level != 0) {
      data = LearnedData(liberated);
    }
  }
  if (character::IsJobLine(user.job, Job::kEvan2) &&
      user.job - JobId(Job::kEvan2) >= kEvanAmplificationJobOffset) {
    const LearnedSkill amplification =
        Learned(user, SkillId::kEvan7MagicAmplification);
    if (amplification.level != 0) {
      data = LearnedData(amplification);
    }
  }
  return data.has_value() ? data->y() : kPercentRate;
}

// The inputs of sub_D03DE0 besides the damage
struct SkillElementInput {
  double element_rate = 1.0;
  double element_add = 0.0;
  int32_t inc_max_damage = 0;
  double element_scale = 0.0;
  double element_reset = 0.0;
};

// sub_D03DE0, the element step of the used skill
[[nodiscard]] double ApplySkillElement(const double damage,
                                       const wz::SkillEntry* entry,
                                       const int32_t level,
                                       const CalcDamageMob& mob,
                                       const SkillElementInput& input) {
  if (entry == nullptr || level == 0) {
    return damage;
  }
  const wz::SkillLevelData data = DamageBranchContext::LevelData(entry, level);
  double element_rate = input.element_rate;
  if (IsSkill(entry->skill_id(), SkillId::kRangerFlameSurge) ||
      entry->skill_id() == kSnapfreezeShotSkillId) {
    element_rate = static_cast<double>(data.x()) / kPercent;
  }
  const int32_t cap = util::AddWrapped(
      input.inc_max_damage, DamageBranchContext::DamageOver(entry, data));
  const auto element = static_cast<size_t>(entry->element());
  const int32_t attribute = element < mob.damaged_elem_attr.size()
                                ? mob.damaged_elem_attr[element]
                                : 0;
  return GetElementDamage(damage, attribute, element_rate, input.element_add,
                          cap, input.element_scale, input.element_reset);
}

// sub_CE1580, the cap a limit break hyper raises to its own MDamageOver
[[nodiscard]] double GetLimitBreakDamageOver(const CalcDamageUser& user,
                                             const int32_t skill_id,
                                             const double damage_over) {
  const bool snipe = IsSkill(skill_id, SkillId::kCrossbowMasterSnipe);
  if (!snipe && !IsAnySkill(skill_id, {SkillId::kShadowerAssassinate1014,
                                       SkillId::kShadowerAssassinate1016})) {
    return damage_over;
  }
  const SkillId hyper = snipe ? SkillId::kCrossbowMasterSnipeLimitBreak
                              : SkillId::kShadowerAssassinateLimitBreak;
  if (LearnedId(user, skill_id).level <= 0) {
    return damage_over;
  }
  const LearnedSkill limit_break = Learned(user, hyper);
  if (limit_break.entry == nullptr || limit_break.level <= 0) {
    return damage_over;
  }
  const double limit =
      std::max(static_cast<double>(DamageBranchContext::DamageOver(
                   limit_break.entry, LearnedData(limit_break))),
               static_cast<double>(kDefaultDamageOver));
  return std::max(damage_over, limit);
}

// sub_D05200, the Kasen damage percent a Kanna fan adds
[[nodiscard]] int32_t GetKannaFanDamageRate(const CalcDamageUser& user,
                                            const int32_t weapon_type) {
  if (weapon_type != static_cast<int32_t>(item::WeaponType::kFan) ||
      !IsKannaJob(user.job)) {
    return 0;
  }
  const LearnedSkill kasen = Learned(user, SkillId::kKanna4Kasen);
  if (kasen.level == 0 || kasen.entry == nullptr) {
    return 0;
  }
  return LearnedData(kasen).dam_r();
}

// sub_985E60, the weapon's incRMA* percent for one skill element
[[nodiscard]] int32_t GetWeaponElementBoost(const int32_t weapon_item_id,
                                            const int32_t element) {
  if (item::GetInventoryType(weapon_item_id) !=
      inventory::InventoryType::kEquip) {
    return 0;
  }
  const wz::ItemTemplate* weapon = wz::ItemInfo::Get().GetItem(weapon_item_id);
  if (weapon == nullptr) {
    return 0;
  }
  const wz::ItemInfoInts& values = weapon->info_ints();
  const int32_t fallback = values.Has(wz::ItemInfoInt::kElemDefault)
                               ? values.Get(wz::ItemInfoInt::kElemDefault)
                               : kPercentRate;
  std::optional<wz::ItemInfoInt> key;
  switch (static_cast<SkillElement>(element)) {
    case SkillElement::kIce:
      key = wz::ItemInfoInt::kIncRmai;
      break;
    case SkillElement::kFire:
      key = wz::ItemInfoInt::kIncRmaf;
      break;
    case SkillElement::kLightning:
      key = wz::ItemInfoInt::kIncRmal;
      break;
    case SkillElement::kPoison:
      key = wz::ItemInfoInt::kIncRmas;
      break;
    case SkillElement::kHoly:
      break;
    default:
      return kPercentRate;
  }
  const int32_t value =
      key.has_value() && values.Has(*key) ? values.Get(*key) : fallback;
  const auto stored = static_cast<int16_t>(value);
  return stored <= 0 ? 0 : stored;
}

[[nodiscard]] bool IsPierrotMob(const int32_t template_id) {
  return std::ranges::contains(kPierrotMobs, template_id);
}

// is_match_pirrot_debuff 0xAF0810
[[nodiscard]] bool IsMatchPierrotDebuff(const int32_t template_id,
                                        const int32_t reason) {
  return (std::ranges::contains(kPierrotDebuff190Mobs, template_id) &&
          reason == kPierrotDebuff190) ||
         (std::ranges::contains(kPierrotDebuff189Mobs, template_id) &&
          reason == kPierrotDebuff189);
}

// CalcDamage::SetPierrotMobDamage 0xD06860
[[nodiscard]] double SetPierrotMobDamage(const CalcDamageUser& user,
                                         const int32_t template_id,
                                         const double damage) {
  const int32_t debuff = Temporary(user, CharacterTemporaryStat::kCapDebuff);
  if (debuff == 0 || !IsPierrotMob(template_id)) {
    return damage;
  }
  const int32_t reason =
      TemporaryReason(user, CharacterTemporaryStat::kCapDebuff) &
      kPierrotReasonMask;
  if (IsMatchPierrotDebuff(template_id, reason)) {
    return kPierrotMatchRate * damage / kPercent;
  }
  return static_cast<double>(debuff) * damage / kPercent;
}

// is_larkness_mix_skill 0xC6DFF0
[[nodiscard]] bool IsLarknessMixSkill(const int32_t skill_id) {
  const int32_t root = skill::GetSkillRoot(skill_id);
  return (character::IsJobBranch(root, Job::kLuminous) ||
          root == JobId(Job::kLuminousJr)) &&
         skill_id / kLarknessMixDigitDivisor % kLarknessMixDigitModulo ==
             kLarknessMixDigit;
}

// FlameWizardSkillInfo::is_flame_orb_attack_skill 0x8AC7F0
[[nodiscard]] bool IsFlameOrbAttackSkill(const int32_t skill_id) {
  return IsAnySkill(skill_id, {SkillId::kFlameWizardOrbitalFlame26,
                               SkillId::kUnknownFlameWizard2Skill28,
                               SkillId::kUnknownFlameWizard3Skill28,
                               SkillId::kFlameWizard4FinalOrbitalFlame10});
}

// get_modifed_level 0xD059C0: the u8 level, raised by the Empress's Prayer
[[nodiscard]] int32_t GetModifiedLevel(const CalcDamageUser& user) {
  int32_t level = user.character_level & kLevelMask;
  if (Temporary(user, CharacterTemporaryStat::kMaxLevelBuff) > 0 &&
      IsAnySkill(
          TemporaryReason(user, CharacterTemporaryStat::kMaxLevelBuff),
          {SkillId::kNoblesseEmpressPrayer, SkillId::kMichael0EmpressPrayer})) {
    level += kEmpressPrayerLevel;
  }
  return level;
}

// get_soul_dungeon_job_correlation 0xAF08E0: 1 strong, 2 weak, 0 neither
[[nodiscard]] int32_t GetSoulDungeonJobCorrelation(const int32_t category,
                                                   const int32_t soul_type) {
  if (category == 0 || category - 1 == soul_type) {
    return kSoulNeutral;
  }
  for (const SoulCorrelation& row : kSoulCorrelations) {
    if (row.category == category) {
      if (row.strong_type == soul_type) {
        return kSoulStrong;
      }
      return row.weak_type == soul_type ? kSoulWeak : kSoulNeutral;
    }
  }
  return kSoulNeutral;
}

// get_inc_soul_damage 0xAF0960
[[nodiscard]] int32_t GetIncSoulDamage(const int32_t category,
                                       const int32_t soul_type) {
  switch (GetSoulDungeonJobCorrelation(category, soul_type)) {
    case kSoulStrong:
      return kSoulStrongDamage;
    case kSoulWeak:
      return kSoulWeakDamage;
    default:
      return 0;
  }
}

// MDamageForPvM v72, the critical rate every magic attack starts at
constexpr int32_t kBaseCriticalRate = 5;
// MDamageForPvM v330, the critical damage max every magic attack starts at
constexpr int32_t kBaseCriticalMax = 50;
// MDamageForPvM v129, the critical damage min every magic attack starts at
constexpr int32_t kBaseCriticalMin = 20;
// SharpEyes n holds the critical rate from bit 8 and the max in the low byte
constexpr int32_t kSharpEyesRateShift = 8;
constexpr int32_t kSharpEyesMaxMask = 0xFF;
// LifeTidal n 1 adds its extra to the damage rate, 2 to the critical rate
constexpr int32_t kLifeTidalDamageMode = 1;
constexpr int32_t kLifeTidalCriticalMode = 2;
// Judgement and FinalJudgement n while their critical bonus is on
constexpr int32_t kJudgementCriticalMode = 1;
// MDamageForPvM caps the 2210013 ignore defense at this
constexpr int32_t kMaxIceIgnoreDefense = 100;
// MDamageForPvM clamps the mob's EVA to this before the hit rate
constexpr int32_t kMaxMobEva = 9999;
// MDamageForPvM dbl_1AC7890, the share of the PSD sudden death rate
constexpr double kSuddenDeathShare = 0.5;
// MDamageForPvM dbl_1AEC280, the share of the rune line on a boss
constexpr double kRuneBossShare = 0.1;
// MDamageForPvM: an MImmune line deals this
constexpr int32_t kImmuneLine = 1;
// MDamageForPvM dbl_1AC7E30 / dbl_1AC8090, the inflation step past 300
constexpr int32_t kInflationThreshold = 300;
constexpr double kInflationDivisor = 1000.0;
constexpr double kInflationScale = 3.0;
// MDamageForPvM: Lv2MDamX adds 50 times its value per level
constexpr int32_t kLevelDamageScale = 50;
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
// MDamageForPvM dbl_1AC7280, the least a line deals before the cap
constexpr double kMinLineDamage = 1.0;
// MDamageForPvM dbl_1AC7890, HalfstatByDebuff halves the damage
constexpr double kHalfstatShare = 0.5;
// MDamageForPvM: the Enrage n is a damage rate times 100
constexpr int32_t kEnrageRateScale = 100;
// MDamageForPvM: a skill of SKILLENTRY +20 type 3 takes FinalAttackDamR
constexpr int32_t kFinalAttackSkillType = 3;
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
  const int32_t sharp_eyes_rate = ClampRate(sharp_eyes >> kSharpEyesRateShift);
  const int32_t sharp_eyes_max = sharp_eyes & kSharpEyesMaxMask;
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
  const int32_t soul_type = locals.magic.mob.soul_type;
  if (context.attack.soul_dungeon &&
      static_cast<uint32_t>(soul_type) <= static_cast<uint32_t>(kMaxSoulType)) {
    context.soul_damage_r =
        GetIncSoulDamage(GetJobCategory(user.job), soul_type);
  }
  context.critical_max = util::AddWrapped(
      context.critical_max,
      util::MulWrapped(context.critical_max,
                       Temporary(user, CharacterTemporaryStat::kIndieCrMaxR)) /
          kPercentRate);
}

constexpr int32_t kRandomCount = static_cast<int32_t>(kCalcDamageRandomCount);

// (int)(GetStarForceDamageRate(class) * line), how the fixed lines end
[[nodiscard]] int32_t StarForceLine(const CalcDamageAttack& attack,
                                    const int32_t line) {
  return util::TruncateToInt32(GetStarForceDamageRate(attack.star_force_class) *
                               static_cast<double>(line));
}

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

// MobStat Stun, Blind, Freeze or Smite, which the abnormal rates read
[[nodiscard]] bool HasAbnormalStatus(const DamageBranchContext& context) {
  return context.MobStatusValue(MobStatFlag::kStun) > 0 ||
         context.MobStatusValue(MobStatFlag::kBlind) > 0 ||
         context.MobStatusValue(MobStatFlag::kFreeze) > 0 ||
         context.MobStatusValue(MobStatFlag::kSmite) > 0;
}

// MDamageForPvM after the critical: the mob's statuses, kind and keydown
void ApplyMagicMobBonus(DamageBranchContext& context,
                        const MDamageLocals& locals) {
  const CalcDamageUser& user = context.user;
  const MDamageMob& magic_mob = locals.magic.mob;
  const CalcDamageAdditional& additional = locals.magic.additional;
  double damage = context.damage;
  if (magic_mob.burned_count != 0 || HasAbnormalStatus(context) ||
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
  const int32_t burned = magic.mob.burned_count;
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

// MDamageForPvM v235, the rate the mob's kind gives
[[nodiscard]] int32_t GetMagicMobKindRate(const DamageBranchContext& context) {
  const CalcDamageUser& user = context.user;
  const CalcDamageMob& mob = context.mob;
  int32_t rate = 0;
  if (!mob.boss || mob.party_bonus_mob) {
    if (!mob.tower) {
      rate = user.psd.nbdam_r;
    }
  } else if (!mob.tower) {
    rate = GetBossDamageRate(user);
  }
  if (mob.tower) {
    rate = util::AddWrapped(rate, user.psd.tower_dam_r);
  }
  if (HasAbnormalStatus(context)) {
    rate = util::AddWrapped(rate, user.psd.abnormal_dam_r);
  }
  return rate;
}

// The rate a party-shared mob status gives: its own n or its party value
[[nodiscard]] int32_t GetOwnedStatusRate(const DamageBranchContext& context,
                                         const MobStatFlag stat) {
  const CalcDamageMobStatus* status = context.MobStatus(stat);
  if (status == nullptr || status->value <= 0) {
    return 0;
  }
  if (status->owner_character_id == context.user.character_id) {
    return status->value;
  }
  const int32_t party_id = context.user.party_id;
  return party_id != 0 && status->party_id == party_id ? status->party_value
                                                       : 0;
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
  int32_t rate =
      util::AddWrapped(util::AddWrapped(user.total_dam_r, user.psd.dip_r),
                       util::AddWrapped(context.mob.set_item_damage_r,
                                        GetMagicMobKindRate(context)));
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

// MDamageForPvM: the passive stat to damage adds
void ApplyMagicStatToDamage(DamageBranchContext& context) {
  const CalcDamageUser& user = context.user;
  const PsdDamageParam& psd = user.psd;
  const auto add = [&context](const int32_t value) {
    context.damage = static_cast<double>(value) + context.damage;
  };
  if (psd.acc2dam > 0) {
    add(util::MulWrapped(psd.acc2dam, user.stat_to_damage_acc) / kPercentRate);
  }
  if (psd.pdd2dam > 0) {
    add(util::MulWrapped(psd.pdd2dam, user.basic_pdd) / kPercentRate);
  }
  if (psd.mdd2dam > 0) {
    add(util::MulWrapped(psd.mdd2dam, user.basic_mdd) / kPercentRate);
  }
  if (psd.lv2dam_x > 0) {
    add(util::MulWrapped(psd.lv2dam_x, user.level));
  }
  if (psd.mhp2dam_x > 0) {
    add(util::MulWrapped(psd.mhp2dam_x, user.max_hp) / kPercentRate);
  }
  if (psd.mmp2dam_x > 0) {
    add(util::MulWrapped(psd.mmp2dam_x, user.max_mp) / kPercentRate);
  }
  const int32_t stance_link =
      Temporary(user, CharacterTemporaryStat::kMichaelStanceLink);
  if (stance_link != 0) {
    context.damage =
        static_cast<double>(stance_link) / kPercent * context.damage;
  }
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
  ApplyMagicStatToDamage(context);
  context.cap = GetMagicDamageCap(context, locals);
  double damage = context.damage;
  if (magic.mob.has_mob_zone && magic.mob_zone > 0) {
    const bool zone_in =
        Temporary(user, CharacterTemporaryStat::kTouchMe) > 0 &&
        magic.touch_me_target;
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
      magic.mob.unknown_640) {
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
