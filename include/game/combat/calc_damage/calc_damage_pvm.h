#ifndef LONEMS_GAME_COMBAT_CALC_DAMAGE_CALC_DAMAGE_PVM_H_
#define LONEMS_GAME_COMBAT_CALC_DAMAGE_CALC_DAMAGE_PVM_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <utility>

#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/damage_branch.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/job/job.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "util/numeric.h"
#include "wz/item_info.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

using job::Job;
using job::JobId;
using mob::MobStatFlag;
using skill::SkillId;
using skill::SkillIdValue;
using stat::CharacterTemporaryStat;

// dbl_1AC7C30, the percent every rate of the formula divides by
inline constexpr double kPercent = 100.0;
inline constexpr int32_t kPercentRate = 100;

// get_max_mob_count 0xCC8CB0 never names more targets than this
inline constexpr int32_t kMaxMobCount = 15;
// GetFixedDamage 0xD0ACE0 counts a storm arrow skill as this many lines
inline constexpr int32_t kStormArrowLines = 6;
// GetFixedDamage 0xD0ACE0 v19: rate per get_correction_job_level job level
inline constexpr std::array<int32_t, 5> kFixedDamageJobRate = {0, 100, 100, 150,
                                                               200};
// GetFixedDamage 0xD0ACE0 v20, the share of each target count (index 1..19)
inline constexpr std::array<int32_t, 20> kFixedDamageMobCountRate = {
    30, 20, 20, 15, 15, 15, 12, 12, 12, 12,
    10, 10, 10, 10, 10, 10, 10, 10, 10, 10};
// GetFixedDamage 0xD0ACE0 rolls the fixed damage in [80, 100] percent
inline constexpr double kFixedDamageRollMin = 80.0;
// GetFixedDamage 0xD0ACE0 dbl_1AC7890, the rounding before the roll
inline constexpr double kFixedDamageRound = 0.5;
// get_correction_job_level 0xD03630 caps the job level at this
inline constexpr int32_t kMaxFixedDamageJobLevel = 4;
// get_job_category 0x5807A0: job % 1000 / 100, Luminous 2 and Xenon 4
inline constexpr int32_t kJobCategoryModulo = 1000;
inline constexpr int32_t kJobsPerBranch = 100;
inline constexpr int32_t kLuminousJobCategory = 2;
inline constexpr int32_t kResHybridJobCategory = 4;
// is_mage_job 0xC693C0: the get_job_category of the magicians
inline constexpr int32_t kMagicianJobCategory = 2;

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
inline constexpr int32_t kEvanAmplificationJobOffset = 5;
// String.wz-only skill whose x get_damage_adjusted_by_elemAttr 0xD03DE0 reads
inline constexpr int32_t kSnapfreezeShotSkillId = 3211003;
// Dark Shock, in String.wz only, split over its lines like 22181002
inline constexpr int32_t kDarkShockSkillId = 32111003;

// is_pierrot_mob 0xAF0770
inline constexpr std::array<int32_t, 4> kPierrotMobs = {8900001, 8900002,
                                                        8900101, 8900102};
// is_match_pirrot_debuff 0xAF0810: the Pierrots each CapDebuff reason matches
inline constexpr std::array<int32_t, 2> kPierrotDebuff190Mobs = {8900002,
                                                                 8900102};
inline constexpr std::array<int32_t, 2> kPierrotDebuff189Mobs = {8900001,
                                                                 8900101};
inline constexpr int32_t kPierrotDebuff190 = 190;
inline constexpr int32_t kPierrotDebuff189 = 189;
// SetPierrotMobDamage 0xD06860 reads the low u16 of the CapDebuff reason
inline constexpr int32_t kPierrotReasonMask = 0xFFFF;
// SetPierrotMobDamage 0xD06860 dbl_1AEE508, the rate of a matching debuff
inline constexpr double kPierrotMatchRate = 50.0;

// get_modifed_level 0xD059C0 reads CharacterData +30 as a u8
inline constexpr int32_t kLevelMask = 0xFF;
// get_modifed_level 0xD059C0 adds this while the Empress's Prayer is on
inline constexpr int32_t kEmpressPrayerLevel = 40;

// get_soul_dungeon_job_correlation 0xAF08E0 results
inline constexpr int32_t kSoulNeutral = 0;
inline constexpr int32_t kSoulStrong = 1;
inline constexpr int32_t kSoulWeak = 2;
// get_inc_soul_damage 0xAF0960, the percent of each correlation
inline constexpr int32_t kSoulStrongDamage = 200;
inline constexpr int32_t kSoulWeakDamage = 30;
// MDamageForPvM reads CMobTemplate +804 only up to this soul type
inline constexpr int32_t kMaxSoulType = 4;

struct SoulCorrelation {
  int32_t category = 0;
  int32_t strong_type = 0;
  int32_t weak_type = 0;
};
// get_soul_dungeon_job_correlation 0xAF08E0, one row per job category
inline constexpr std::array<SoulCorrelation, 5> kSoulCorrelations = {{
    {.category = 1, .strong_type = 3, .weak_type = 1},
    {.category = 2, .strong_type = 0, .weak_type = 4},
    {.category = 3, .strong_type = 4, .weak_type = 3},
    {.category = 4, .strong_type = 2, .weak_type = 0},
    {.category = 5, .strong_type = 1, .weak_type = 2},
}};

// is_storm_arrow_skill 0xD028F0, sorted
inline constexpr std::array kStormArrowSkills = {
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

[[nodiscard]] inline bool IsSkill(const int32_t skill_id, const SkillId id) {
  return skill_id == SkillIdValue(id);
}

[[nodiscard]] inline bool IsAnySkill(const int32_t skill_id,
                                     const std::initializer_list<SkillId> ids) {
  return std::ranges::any_of(
      ids, [skill_id](const SkillId id) { return IsSkill(skill_id, id); });
}

// is_storm_arrow_skill 0xD028F0
[[nodiscard]] inline bool IsStormArrowSkill(const int32_t skill_id) {
  return std::ranges::binary_search(kStormArrowSkills, skill_id, {},
                                    SkillIdValue);
}

// The 0..100 clamp MDamageForPvM gives every critical rate source
[[nodiscard]] inline int32_t ClampRate(const int32_t value) {
  return value <= 0 ? 0 : std::min(value, kPercentRate);
}

[[nodiscard]] inline int32_t AtLeastZero(const int32_t value) {
  return value <= 0 ? 0 : value;
}

[[nodiscard]] inline int32_t Temporary(const CalcDamageUser& user,
                                       const CharacterTemporaryStat stat) {
  return user.temporary_stats != nullptr ? user.temporary_stats->GetValue(stat)
                                         : 0;
}

[[nodiscard]] inline int32_t TemporaryReason(
    const CalcDamageUser& user, const CharacterTemporaryStat stat) {
  return user.temporary_stats != nullptr ? user.temporary_stats->GetReason(stat)
                                         : 0;
}

[[nodiscard]] inline int32_t TemporaryExtra(const CalcDamageUser& user,
                                            const CharacterTemporaryStat stat,
                                            const size_t index) {
  return user.temporary_stats != nullptr
             ? user.temporary_stats->GetExtra(stat, index)
             : 0;
}

// SecondaryStat::GetIndieTempStatValue 0xD07DF0 / IndieTempStat::GetValue
[[nodiscard]] inline int32_t IndieValueOfReason(
    const CalcDamageUser& user, const CharacterTemporaryStat stat,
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
[[nodiscard]] inline LearnedSkill Learned(const CalcDamageUser& user,
                                          const SkillId id) {
  return user.skills != nullptr ? user.skills->GetSkill(SkillIdValue(id))
                                : LearnedSkill{};
}

[[nodiscard]] inline LearnedSkill LearnedId(const CalcDamageUser& user,
                                            const int32_t skill_id) {
  return user.skills != nullptr ? user.skills->GetSkill(skill_id)
                                : LearnedSkill{};
}

// GetLevelData on a learned skill, which is only read when it is learned
[[nodiscard]] inline wz::SkillLevelData LearnedData(const LearnedSkill& skill) {
  return DamageBranchContext::LevelData(skill.entry, skill.level);
}

// is_flamewizard_job 0x89BB40
[[nodiscard]] inline bool IsFlameWizardJob(const int32_t job) {
  return job == JobId(Job::kFlameWizard) || job == JobId(Job::kFlameWizard2) ||
         job == JobId(Job::kFlameWizard3) || job == JobId(Job::kFlameWizard4);
}

[[nodiscard]] inline bool IsKannaJob(const int32_t job) {
  return job::IsJobBranch(job, Job::kKanna) || job == JobId(Job::kKannaJr);
}

[[nodiscard]] inline bool IsPhantomJob(const int32_t job) {
  return job::IsJobBranch(job, Job::kPhantom) || job == JobId(Job::kPhantomJr);
}

// get_job_level_detail 0x63DD40
[[nodiscard]] inline int32_t GetJobLevelDetail(const int32_t job) {
  if (job::IsBeginnerJob(job) || job % 100 == 0 ||
      job == JobId(Job::kCannonShooter) || job == JobId(Job::kDAvenger) ||
      job == JobId(Job::kJett)) {
    return 1;
  }
  const int32_t detail = (job % 10) + 2;
  if (job::IsDualJob(job)) {
    if (detail < 2) {
      return 0;
    }
    if (detail <= 6) {
      return detail;
    }
  }
  if (detail >= 2 && (detail <= 4 || (detail <= 10 && job::IsEvanJob(job)))) {
    return detail;
  }
  return 0;
}

// get_correction_job_level 0xD03630: job level GetFixedDamage rates a root by
[[nodiscard]] inline int32_t GetFixedDamageJobLevel(const int32_t root) {
  int32_t detail = GetJobLevelDetail(root);
  if (job::IsJobLine(root, Job::kDual1)) {
    detail = detail < 6 ? 3 : (root / 10) - 39;
  } else if (job::IsJobBranch(root, Job::kEvan) ||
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
[[nodiscard]] inline int32_t GetJobCategory(const int32_t job) {
  if (job::IsJobBranch(job, Job::kLuminous)) {
    return kLuminousJobCategory;
  }
  if (job::IsJobBranch(job, Job::kResHybrid)) {
    return kResHybridJobCategory;
  }
  return job % kJobCategoryModulo / kJobsPerBranch;
}

// is_mage_job 0xC693C0
[[nodiscard]] inline bool IsMageJob(const int32_t job) {
  return GetJobCategory(job) == kMagicianJobCategory;
}

// get_max_mob_count 0xCC8CB0 outside PvP
[[nodiscard]] inline int32_t GetMaxMobCount(const wz::SkillEntry& entry,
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
[[nodiscard]] inline int32_t GetFixedDamage(const CalcDamageUser& user,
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

// get_mastery_from_skill 0xCDD8E0: writes x to out whether learned or not
[[nodiscard]] inline int32_t GetMasteryFromSkill(const CalcDamageUser& user,
                                                 const SkillId id,
                                                 int32_t* const out = nullptr) {
  const LearnedSkill learned = Learned(user, id);
  const bool has = learned.level != 0 && learned.entry != nullptr;
  if (out != nullptr) {
    *out = has ? LearnedData(learned).x() : 0;
  }
  return has ? LearnedData(learned).mastery() : 0;
}

// The upgrade's mastery when it has one, else the base skill's
[[nodiscard]] inline int32_t GetUpgradedMastery(const CalcDamageUser& user,
                                                const SkillId base,
                                                const SkillId upgrade,
                                                int32_t* const base_out) {
  const int32_t base_mastery = GetMasteryFromSkill(user, base, base_out);
  const int32_t upgraded = GetMasteryFromSkill(user, upgrade);
  return upgraded != 0 ? upgraded : base_mastery;
}

// get_magic_mastery_for_job 0xCDE680: lines adding upgrade x to the base x
[[nodiscard]] inline int32_t GetAddedMagicMastery(const CalcDamageUser& user,
                                                  const SkillId base,
                                                  const SkillId upgrade,
                                                  int32_t* const mad) {
  const int32_t base_mastery = GetMasteryFromSkill(user, base, mad);
  int32_t upgrade_x = 0;
  const int32_t upgraded = GetMasteryFromSkill(user, upgrade, &upgrade_x);
  if (upgraded == 0) {
    return base_mastery;
  }
  if (mad != nullptr) {
    *mad += upgrade_x;
  }
  return upgraded;
}

// get_magic_mastery_for_job 0xCDE680: the x SecondaryStat::SetFrom adds to MAD
[[nodiscard]] inline int32_t GetMagicMastery(const CalcDamageUser& user,
                                             const int32_t weapon_type,
                                             int32_t* const mad = nullptr) {
  const int32_t job = user.job;
  if (IsKannaJob(job)) {
    if (weapon_type != std::to_underlying(item::WeaponType::kFan)) {
      return 0;
    }
    const int32_t mana_font =
        GetMasteryFromSkill(user, SkillId::kKannaJrManaFont, mad);
    if (mana_font == 0) {
      return 0;
    }
    const int32_t kasen = GetMasteryFromSkill(user, SkillId::kKanna4Kasen, mad);
    return kasen != 0 ? kasen : mana_font;
  }
  if (job::IsJobLine(job, Job::kEvan) || job::IsJobLine(job, Job::kEvan2)) {
    return GetAddedMagicMastery(user, SkillId::kEvan4SpellMastery,
                                SkillId::kEvan9MagicMastery, mad);
  }
  if (job::IsJobLine(job, Job::kLuminous) ||
      job::IsJobLine(job, Job::kLuminous2)) {
    return GetAddedMagicMastery(user, SkillId::kLuminous2SpellMastery,
                                SkillId::kLuminous4MagicMastery, mad);
  }
  if (job::IsJobLine(job, Job::kBMage) || job::IsJobLine(job, Job::kBMage2)) {
    return GetAddedMagicMastery(user, SkillId::kBMage2StaffMastery,
                                SkillId::kBMage4StaffExpert, mad);
  }
  if (job::IsJobLine(job, Job::kFlameWizard) ||
      job::IsJobLine(job, Job::kFlameWizard2)) {
    return GetAddedMagicMastery(user, SkillId::kFlameWizard2SpellControl,
                                SkillId::kFlameWizard4PureMagic, mad);
  }
  if (job::IsJobLine(job, Job::kWizardFirePoison)) {
    const int32_t base =
        GetMasteryFromSkill(user, SkillId::kWizardFirePoisonSpellMastery, mad);
    const int32_t ifrit =
        GetMasteryFromSkill(user, SkillId::kArchmageFirePoisonIfrit);
    return ifrit <= 0 ? base : ifrit;
  }
  if (job::IsJobLine(job, Job::kWizardThunderCold)) {
    const int32_t base =
        GetMasteryFromSkill(user, SkillId::kWizardThunderColdSpellMastery, mad);
    const int32_t elquines =
        GetMasteryFromSkill(user, SkillId::kArchmageThunderColdElquines);
    return elquines <= 0 ? base : elquines;
  }
  if (job::IsJobLine(job, Job::kCleric)) {
    return GetUpgradedMastery(user, SkillId::kClericSpellMastery,
                              SkillId::kPriestHolyFocus, mad);
  }
  if (job::IsBeastTamerJob(job)) {
    return GetMasteryFromSkill(user, SkillId::kBeastTamerJrBeastScepterMastery,
                               mad);
  }
  return 0;
}

// get_amplification 0xCDF5B0 with no skill: the y of the job's amplification
[[nodiscard]] inline int32_t GetAmplification(const CalcDamageUser& user) {
  std::optional<wz::SkillLevelData> data;
  if (skill::CheckSkillRoot(
          user.job, SkillIdValue(SkillId::kFlameWizard3LiberatedMagic))) {
    const LearnedSkill liberated =
        Learned(user, SkillId::kFlameWizard3LiberatedMagic);
    if (liberated.level != 0) {
      data = LearnedData(liberated);
    }
  }
  if (job::IsJobLine(user.job, Job::kEvan2) &&
      user.job - JobId(Job::kEvan2) >= kEvanAmplificationJobOffset) {
    const LearnedSkill amplification =
        Learned(user, SkillId::kEvan7MagicAmplification);
    if (amplification.level != 0) {
      data = LearnedData(amplification);
    }
  }
  return data.has_value() ? data->y() : kPercentRate;
}

// The inputs of get_damage_adjusted_by_elemAttr 0xD03DE0 besides the damage
struct SkillElementInput {
  double element_rate = 1.0;
  double element_add = 0.0;
  int32_t inc_max_damage = 0;
  double element_scale = 0.0;
  double element_reset = 0.0;
};

// get_damage_adjusted_by_elemAttr 0xD03DE0, the element step of the used skill
[[nodiscard]] inline double ApplySkillElement(const double damage,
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

// CSkillInfo::GetAdvancedMaxDamageOverByHyper 0xCE1580: hyper's MDamageOver cap
[[nodiscard]] inline double GetLimitBreakDamageOver(const CalcDamageUser& user,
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

// CalcDamage_GetKannaFanDamR 0xD05200: Kasen damage percent of a Kanna fan
[[nodiscard]] inline int32_t GetKannaFanDamageRate(const CalcDamageUser& user,
                                                   const int32_t weapon_type) {
  if (weapon_type != std::to_underlying(item::WeaponType::kFan) ||
      !IsKannaJob(user.job)) {
    return 0;
  }
  const LearnedSkill kasen = Learned(user, SkillId::kKanna4Kasen);
  if (kasen.level == 0 || kasen.entry == nullptr) {
    return 0;
  }
  return LearnedData(kasen).dam_r();
}

// CItemInfo::GetEquipElemIncRate 0x985E60: weapon incRMA* percent of an element
[[nodiscard]] inline int32_t GetWeaponElementBoost(const int32_t weapon_item_id,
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

[[nodiscard]] inline bool IsPierrotMob(const int32_t template_id) {
  return std::ranges::contains(kPierrotMobs, template_id);
}

// is_match_pirrot_debuff 0xAF0810
[[nodiscard]] inline bool IsMatchPierrotDebuff(const int32_t template_id,
                                               const int32_t reason) {
  return (std::ranges::contains(kPierrotDebuff190Mobs, template_id) &&
          reason == kPierrotDebuff190) ||
         (std::ranges::contains(kPierrotDebuff189Mobs, template_id) &&
          reason == kPierrotDebuff189);
}

// CalcDamage::SetPierrotMobDamage 0xD06860
[[nodiscard]] inline double SetPierrotMobDamage(const CalcDamageUser& user,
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

// FlameWizardSkillInfo::is_flame_orb_attack_skill 0x8AC7F0
[[nodiscard]] inline bool IsFlameOrbAttackSkill(const int32_t skill_id) {
  return IsAnySkill(skill_id, {SkillId::kFlameWizardOrbitalFlame26,
                               SkillId::kUnknownFlameWizard2Skill28,
                               SkillId::kUnknownFlameWizard3Skill28,
                               SkillId::kFlameWizard4FinalOrbitalFlame10});
}

// get_modifed_level 0xD059C0: the u8 level, raised by the Empress's Prayer
[[nodiscard]] inline int32_t GetModifiedLevel(const CalcDamageUser& user) {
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
[[nodiscard]] inline int32_t GetSoulDungeonJobCorrelation(
    const int32_t category, const int32_t soul_type) {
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
[[nodiscard]] inline int32_t GetIncSoulDamage(const int32_t category,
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

// P/MDamageForPvM v594 / v72, the critical rate every attack starts at
inline constexpr int32_t kBaseCriticalRate = 5;
// P/MDamageForPvM v606 / v129, the critical damage min every base gets
inline constexpr int32_t kBaseCriticalMin = 20;
// P/MDamageForPvM v611 / v330, the critical damage max every attack starts at
inline constexpr int32_t kBaseCriticalMax = 50;
// SharpEyes and BullsEye n hold the critical rate from bit 8, the max below
inline constexpr int32_t kCriticalPackRateShift = 8;
inline constexpr int32_t kCriticalPackMaxMask = 0xFF;
// Judgement and FinalJudgement n while their critical bonus is on
inline constexpr int32_t kJudgementCriticalMode = 1;
// LifeTidal n 1 adds its extra to the damage rate, 2 to the critical rate
inline constexpr int32_t kLifeTidalDamageMode = 1;
inline constexpr int32_t kLifeTidalCriticalMode = 2;
// 0xD3075F / 0xD307AC test these bits of SpiritLink n
inline constexpr int32_t kSpiritLinkCriticalRateBit = 0x2;
inline constexpr int32_t kSpiritLinkCriticalDamageBit = 0x1;
// P/MDamageForPvM clamp the mob's EVA to this before the hit rate
inline constexpr int32_t kMaxMobEva = 9999;
// P/MDamageForPvM dbl_1AC7890, the share of the PSD sudden death rate
inline constexpr double kSuddenDeathShare = 0.5;
// P/MDamageForPvM: a PImmune or MImmune line deals this
inline constexpr int32_t kImmuneLine = 1;
// P/MDamageForPvM dbl_1AC7E30 / dbl_1AC8090, the inflation step past 300
inline constexpr int32_t kInflationThreshold = 300;
inline constexpr double kInflationDivisor = 1000.0;
inline constexpr double kInflationScale = 3.0;
// P/MDamageForPvM: Lv2PDamX and Lv2MDamX add 50 times their value per level
inline constexpr int32_t kLevelDamageScale = 50;
// P/MDamageForPvM dbl_1AC7280, the least a line deals before the cap
inline constexpr double kMinLineDamage = 1.0;
// P/MDamageForPvM dbl_1AC7890, HalfstatByDebuff halves the damage
inline constexpr double kHalfstatShare = 0.5;
// P/MDamageForPvM: the Enrage n is a damage rate times 100
inline constexpr int32_t kEnrageRateScale = 100;
// P/MDamageForPvM: a skill of SKILLENTRY +20 type 3 takes FinalAttackDamR
inline constexpr int32_t kFinalAttackSkillType = 3;

// (int)(GetStarForceDamageRate(class) * line), how a fixed line ends
[[nodiscard]] inline int32_t StarForceLine(const CalcDamageAttack& attack,
                                           const int32_t line) {
  return util::TruncateToInt32(GetStarForceDamageRate(attack.star_force_class) *
                               static_cast<double>(line));
}

// check_skill_root 0xCD99E0 with the Phantom stolen skill case
[[nodiscard]] inline bool CheckSkillRootOrStolen(const int32_t job,
                                                 const SkillId id) {
  return (IsPhantomJob(job) && IsStealableSkill(SkillIdValue(id))) ||
         skill::CheckSkillRoot(job, SkillIdValue(id));
}

// is_mirror_excepted_skill 0xC6EA40, the skills a shadow never copies
[[nodiscard]] inline bool IsMirrorExceptedSkill(const int32_t skill_id) {
  return IsAnySkill(
      skill_id, {SkillId::kDual3Flashbang, SkillId::kResHybrid3Triangulation});
}

// MobStat Stun, Blind, Freeze or Smite, which the abnormal rates read
[[nodiscard]] inline bool HasAbnormalStatus(
    const DamageBranchContext& context) {
  return context.MobStatusValue(MobStatFlag::kStun) > 0 ||
         context.MobStatusValue(MobStatFlag::kBlind) > 0 ||
         context.MobStatusValue(MobStatFlag::kFreeze) > 0 ||
         context.MobStatusValue(MobStatFlag::kSmite) > 0;
}

// The rate a party-shared mob status gives: its own n or its party value
[[nodiscard]] inline int32_t GetOwnedStatusRate(
    const DamageBranchContext& context, const MobStatFlag stat) {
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

// P/MDamageForPvM v460 / v235, the rate the mob's kind gives
[[nodiscard]] inline int32_t GetMobKindRate(
    const DamageBranchContext& context) {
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

// P/M damage for PvM and SvM: the passive stat to damage adds
[[nodiscard]] inline double AddStatToDamage(const CalcDamageUser& user,
                                            double damage) {
  const PsdDamageParam& psd = user.psd;
  const auto add = [&damage](const int32_t value) {
    damage = static_cast<double>(value) + damage;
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
  return damage;
}

// P/M damage for PvM and SvM: the MichaelStanceLink n percent
[[nodiscard]] inline double ApplyStanceLink(const CalcDamageUser& user,
                                            const double damage) {
  const int32_t stance_link =
      Temporary(user, CharacterTemporaryStat::kMichaelStanceLink);
  if (stance_link != 0) {
    return static_cast<double>(stance_link) / kPercent * damage;
  }
  return damage;
}

// The stat to damage adds, then the stance link, on a PvM call's damage
inline void ApplyStatToDamage(DamageBranchContext& context) {
  context.damage = ApplyStanceLink(
      context.user, AddStatToDamage(context.user, context.damage));
}

// ApplyGuidedBulletDamage 0xD08120: Parrotargetting's x on the GuidedBullet mob
[[nodiscard]] inline double ApplyGuidedBullet(const CalcDamageUser& user,
                                              const MDamageInput& extra,
                                              const int32_t mob_id,
                                              const double damage) {
  const LearnedSkill parrot = Learned(user, SkillId::kCaptainParrotargetting);
  if (parrot.level <= 0 || parrot.entry == nullptr || !extra.guided_bullet ||
      extra.guided_bullet_mob_id != mob_id) {
    return damage;
  }
  return static_cast<double>(
             util::AddWrapped(LearnedData(parrot).x(), kPercentRate)) *
         damage / kPercent;
}

// A Kanna's total MAD plus Elemental Blessing's one MAD per y max HP
[[nodiscard]] inline int32_t AddElementalBlessingMad(const CalcDamageUser& user,
                                                     const int32_t total_mad) {
  if (!IsKannaJob(user.job)) {
    return total_mad;
  }
  const LearnedSkill blessing =
      Learned(user, SkillId::kKannaJrElementalBlessing);
  if (blessing.level <= 0 || blessing.entry == nullptr) {
    return total_mad;
  }
  const int32_t hp_per_mad = LearnedData(blessing).y();
  if (hp_per_mad == 0) {
    return total_mad;
  }
  return util::AddWrapped(total_mad, user.basic_max_hp / hp_per_mad);
}

// Elemental Drain's stacks (CTS DotBasedBuff) at Fervent Drain's x when it
// has one, else Elemental Drain's
[[nodiscard]] inline double ApplyElementalDrain(const CalcDamageUser& user,
                                                const double damage) {
  const int32_t drain = Temporary(user, CharacterTemporaryStat::kDotBasedBuff);
  if (drain <= 0 ||
      !IsSkill(TemporaryReason(user, CharacterTemporaryStat::kDotBasedBuff),
               SkillId::kWizardFirePoisonElementalDrain)) {
    return damage;
  }
  const LearnedSkill elemental_drain =
      Learned(user, SkillId::kWizardFirePoisonElementalDrain);
  if (elemental_drain.level <= 0 || elemental_drain.entry == nullptr) {
    return damage;
  }
  const LearnedSkill fervent =
      Learned(user, SkillId::kArchmageFirePoisonFerventDrain);
  int32_t per_stack = fervent.level > 0 && fervent.entry != nullptr
                          ? LearnedData(fervent).x()
                          : 0;
  if (per_stack <= 0) {
    per_stack = LearnedData(elemental_drain).x();
  }
  return static_cast<double>(util::MulWrapped(drain, per_stack)) / kPercent *
             damage +
         damage;
}

}  // namespace lonems::game::combat

#endif  // LONEMS_GAME_COMBAT_CALC_DAMAGE_CALC_DAMAGE_PVM_H_
