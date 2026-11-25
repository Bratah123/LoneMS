#include "game/combat/calc_damage/calc_damage_summon.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>

#include "game/combat/active_skill_consume.h"
#include "game/combat/calc_damage/attack_post_step.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/combat/calc_damage/damage_branch.h"
#include "game/job/job.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

namespace {

using job::Job;
using mob::MobStatFlag;
using skill::SkillId;
using skill::SkillIdValue;
using stat::CharacterTemporaryStat;

// CSummonedBase::LoadAttackInfo 0xD65D40 .. 0xD65E6F: magic at nAIType 0
constexpr std::array kMagicSummonedAttackSkills = {
    SkillId::kNoviceOzFlame,
    SkillId::kArchmageFirePoisonIfrit,
    SkillId::kMageThunderColdThunderstorm,
    SkillId::kArchmageThunderColdElquines,
    SkillId::kBishopBahamut,
    SkillId::kFlameWizardFlame,
    SkillId::kFlameWizard3Ifrit,
    SkillId::kFlameWizard3CinderMaelstrom,
    SkillId::kEvan9SummonOnyxDragon,
    SkillId::kBMage3SummonReaperBuff,
    SkillId::kKanna3KishinShoukan,
    SkillId::kBeastTamerLilFort,
    SkillId::kBeastTamer2BroAttack,
};
// is_bmage_summoned_death_skill 0x583750
constexpr std::array kBMageSummonedDeathSkills = {
    SkillId::kBMageCondemnation,
    SkillId::kBMage2GrimContract,
    SkillId::kBMage3GrimContractIi,
    SkillId::kBMage4GrimContractIii,
};
// is_self_destruct_summon_skill 0xC696F0
constexpr std::array kSelfDestructSummonedSkills = {
    SkillId::kMechanic2RoboLauncherRm7,
    SkillId::kMechanic3RockNShock,
    SkillId::kMechanic3SupportUnitHEx,
    SkillId::kMechanic4EnhancedSupportUnit,
    SkillId::kMechanic4BotsNTots,
    SkillId::kUnknownMechanic4Skill1011,
    SkillId::kCannonShooter4AnchorsAweigh,
    SkillId::kUnknownKanna2Skill10,
};
// is_flamewizard_summon_skill 0xD43970: TryDoingAttack returns at once
constexpr std::array kFlameElementalSkills = {
    SkillId::kFlameWizardFlameElemental,
    SkillId::kFlameWizard2GreaterFlameElemental,
    SkillId::kFlameWizard3GrandFlameElemental,
    SkillId::kFlameWizard4FinalFlameElemental,
};
// CSummonedBase::LoadAttackInfo 0xD65CE5: at nAIType 1 only 42100010 is magic
constexpr int32_t kSummonDieAiType = 1;
// CSummonedBase::LoadAttackInfo 0xD65D32: the list below is for nAIType 0
constexpr int32_t kSummonOwnAttackAiType = 0;
// CSummoned::Init 0xD5FE80: the CSummoned +0x114 nAssistType that makes an
// Evil Eye take Domination's damage
constexpr int32_t kAttackAssistType = 1;
// PDamageForSvM 0xD2B783: the SpiritLink n whose skill's v is added
constexpr SkillId kSpiritLinkRateSkill = SkillId::kValkyrieAllAboard15;
// calc_accr 0xD03490 a5 / a6, which the SvM functions pass as 0
constexpr int32_t kSummonedHitPsdAr = 0;
constexpr int32_t kSummonedHitTemporaryAr = 0;
// PDamageForSvM 0xD2B0A5: a fixDamage mob takes half GetFixedDamage
constexpr int32_t kFixedDamageShare = 2;
// GetFixedDamage a7, which the SvM functions pass as 0
constexpr int32_t kSummonedTargetPlus = 0;
// The LifeTidal n whose extra sets the base by HP (0xD2B423)
constexpr int32_t kSummonLifeTidalHpMode = 3;
// PDamageForSvM 0xD2BBEC: Unknown55's n is divided by dbl_1B0AFB0
constexpr double kUnknown55Divisor = -100.0;

int32_t MobStatusValue(const CalcDamageMob& mob, const MobStatFlag stat) {
  const CalcDamageMobStatus* status = mob.FindStatus(stat);
  return status != nullptr ? status->value : 0;
}

// is_nightlord_job, is_captain_job and is_cannonshooter_job
bool IsMasteryAttackTypeJob(const int32_t job) {
  return job::IsJobLine(job, Job::kAssassin) ||
         job::IsJobLine(job, Job::kGunslinger) ||
         job::IsJobLine(job, Job::kCannonShooter2) ||
         job == job::JobId(Job::kCannonShooter);
}

// The SvM prefix: fixDamage, the hit and the immunities. A value is the line
std::optional<int32_t> RunSummonedPrefix(const CalcDamageRandoms& randoms,
                                         const CalcDamageUser& user,
                                         const CalcDamageSkill& skill,
                                         const CalcDamageMob& mob,
                                         const CalcDamageAttack& attack,
                                         const bool magic) {
  if (mob.fixed_damage != 0) {
    const int32_t fixed =
        GetFixedDamage(user, skill.skill_id, skill.level, mob.fixed_damage,
                       randoms[0], kSummonedTargetPlus) /
        kFixedDamageShare;
    return util::TruncateToInt32(
        GetStarForceDamageRate(attack.star_force_class) *
        static_cast<double>(fixed));
  }
  const int32_t hit =
      GetHitRate(user.total_acc, std::clamp(mob.eva, 0, kMaxMobEva),
                 GetModifiedLevel(user), mob.level, kSummonedHitPsdAr,
                 kSummonedHitTemporaryAr);
  if (static_cast<double>(hit) <
          GetRand(randoms[0], util::kPercentDouble, 0.0) ||
      MobStatusValue(mob, MobStatFlag::kInvincible) != 0) {
    return 0;
  }
  const auto roll = static_cast<int32_t>(
      randoms[1] % static_cast<uint32_t>(util::kPercent32));
  const bool ignore_all =
      Temporary(user, CharacterTemporaryStat::kIgnoreAllImmune) != 0;
  bool immune = false;
  if (magic) {
    immune = MobStatusValue(mob, MobStatFlag::kMImmune) != 0 &&
             roll > Temporary(user, CharacterTemporaryStat::kRespectMImmune);
  } else {
    immune = mob.unknown_immune_696 ||
             (MobStatusValue(mob, MobStatFlag::kPImmune) != 0 &&
              roll > Temporary(user, CharacterTemporaryStat::kRespectPImmune));
  }
  if (immune && !ignore_all) {
    return kImmuneLine;
  }
  return std::nullopt;
}

// get_damage_adjusted_by_elemAttr 0xD03DE0, SvM: no add, cap raise or reset
double ApplySummonedElement(const double damage, const CalcDamageUser& user,
                            const CalcDamageSkill& skill,
                            const CalcDamageMob& mob,
                            const double element_rate) {
  const double scale =
      mob.owned_element.value != 0
          ? ScaleOwnedElementModifier(user.character_id, user.party_id,
                                      mob.owned_element)
          : 0.0;
  return ApplySkillElement(
      damage, wz::SkillInfo::Get().GetSkill(skill.skill_id), skill.level, mob,
      {.element_rate = element_rate,
       .element_add = 0.0,
       .inc_max_damage = 0,
       .element_scale = scale,
       .element_reset = 0.0});
}

// BasicStat +6 nDIPr, the multilateral rate, the set OptionToMob rate, Dark
// Omen's a17 for P, then the Kanna fan rate
int32_t GetSummonedDamageRate(const CalcDamageUser& user,
                              const CalcDamageSkill& skill,
                              const CalcDamageMob& mob,
                              const CalcDamageAttack& attack,
                              const bool magic) {
  int32_t rate = util::AddWrapped(user.psd.dip_r, user.multilateral_damage_r);
  rate = util::AddWrapped(mob.set_item_damage_r, rate);
  if (!magic && IsSkill(skill.skill_id, SkillId::kNightWalker4DarkOmen)) {
    rate = util::AddWrapped(rate, user.total_dam_r);
  }
  return util::AddWrapped(GetKannaFanDamageRate(user, attack.weapon_type),
                          rate);
}

// The mob zone rate of the SvM functions (0xD2BAC8 / 0xD2C695)
double ApplySummonedMobZone(const CalcDamageUser& user,
                            const MDamageInput& extra, const double damage) {
  if (!extra.mob.has_mob_zone || extra.mob_zone <= 0) {
    return damage;
  }
  const bool zone_in =
      Temporary(user, CharacterTemporaryStat::kMobZoneState) > 0 &&
      extra.in_mob_zone_state;
  return static_cast<double>(zone_in ? extra.mob.mob_zone_in_rate
                                     : extra.mob.mob_zone_out_rate) *
         damage / util::kPercentDouble;
}

// get_mechanic_mastery 0xCDE970: Robot Mastery's x while it is learned
int32_t GetRobotMasteryRate(const CalcDamageUser& user) {
  const LearnedSkill robot = Learned(user, SkillId::kMechanic4RobotMastery);
  if (robot.level <= 0 || robot.entry == nullptr) {
    return 0;
  }
  return LearnedData(robot).x();
}

// PDamageForSvM 0xD2B783: the v of SpiritLink's skill for one SpiritLink n
int32_t GetSpiritLinkSummonRate(const CalcDamageUser& user) {
  if (!IsSkill(Temporary(user, CharacterTemporaryStat::kSpiritLink),
               kSpiritLinkRateSkill)) {
    return 0;
  }
  const LearnedSkill link = LearnedId(
      user, TemporaryReason(user, CharacterTemporaryStat::kSpiritLink));
  if (link.entry == nullptr) {
    return 0;
  }
  return DamageBranchContext::LevelData(link.entry, link.level).v();
}

// PDamageForSvM 0xD2B86A: Rolling Rainbow under BuckShot takes its skill's y
double ApplyBuckShot(const CalcDamageUser& user, const CalcDamageSkill& skill,
                     const double damage) {
  const int32_t level = Temporary(user, CharacterTemporaryStat::kBuckShot);
  if (level <= 0 ||
      !IsSkill(skill.skill_id, SkillId::kCannonShooter4RollingRainbow)) {
    return damage;
  }
  double rate = util::kPercentDouble;
  if (const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(
          TemporaryReason(user, CharacterTemporaryStat::kBuckShot))) {
    rate =
        static_cast<double>(DamageBranchContext::LevelData(entry, level).y());
  }
  return rate / util::kPercentDouble * damage;
}

}  // namespace

bool IsMagicSummonedAttack(const int32_t skill_id, const int32_t ai_type,
                           const int32_t owner_job) {
  // TryDoingAttack 0xD5628D gives a soul MP skill is_mage_job of the owner
  if (IsSoulMpSkill(skill_id)) {
    return IsMageJob(owner_job);
  }
  if (ai_type == kSummonDieAiType) {
    return IsSkill(skill_id, SkillId::kUnknownKanna2Skill10);
  }
  if (ai_type != kSummonOwnAttackAiType) {
    return false;
  }
  return skill::IsSkillIn(kMagicSummonedAttackSkills, skill_id) ||
         IsSoulMpSummonSkill(skill_id) || IsBMageSummonedDeathSkill(skill_id);
}

bool IsBMageSummonedDeathSkill(const int32_t skill_id) {
  return skill::IsSkillIn(kBMageSummonedDeathSkills, skill_id);
}

int32_t GetSummonedMasteryAttackType(const int32_t skill_id,
                                     const int32_t job) {
  return IsSkill(skill_id, SkillId::kRangerPhoenix) ||
                 IsSkill(skill_id, SkillId::kSniperFreezer) ||
                 IsMasteryAttackTypeJob(job)
             ? 1
             : 0;
}

int32_t GetSummonedInitDamage(const CalcDamageSkillSource& skills,
                              const int32_t skill_id, const int32_t level,
                              const int32_t assist_type) {
  if (IsSkill(skill_id, SkillId::kSpearmanEvilEye) &&
      assist_type == kAttackAssistType) {
    const LearnedSkill domination = skills.GetSkill(
        skill::SkillIdValue(SkillId::kDragonKnightEvilEyeOfDomination));
    if (domination.level > 0 && domination.entry != nullptr) {
      return DamageBranchContext::LevelData(domination.entry, domination.level)
          .damage();
    }
  }
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
  if (entry == nullptr) {
    return 0;
  }
  const wz::SkillLevelData data = DamageBranchContext::LevelData(entry, level);
  return IsSkill(skill_id, SkillId::kMageFirePoisonViralSlime) ? data.dot()
                                                               : data.damage();
}

std::optional<int32_t> GetSummonedAttackDamage(
    const CalcDamageSkillSource& skills, const int32_t skill_id,
    const int32_t init_damage, const int32_t attack_skill_id,
    const int32_t target_count) {
  const int32_t looked_up = attack_skill_id != 0 ? attack_skill_id : skill_id;
  if (job::IsJobBranch(skill::GetSkillRoot(looked_up), Job::kWildHunter)) {
    return std::nullopt;
  }
  if (attack_skill_id <= 0) {
    if (!IsSkill(skill_id, SkillId::kMageThunderColdThunderstorm) ||
        target_count <= 0) {
      return init_damage;
    }
    const LearnedSkill storm = skills.GetSkill(skill_id);
    if (storm.level <= 0 || storm.entry == nullptr) {
      return init_damage;
    }
    const wz::SkillLevelData data =
        DamageBranchContext::LevelData(storm.entry, storm.level);
    const int32_t missing = util::SubWrapped(data.mob_count(), target_count);
    if (missing <= 0) {
      return init_damage;
    }
    return util::AddWrapped(init_damage, util::MulWrapped(missing, data.y()));
  }
  if (!IsSkill(attack_skill_id, SkillId::kDragonKnightEvilEyeShock)) {
    return init_damage;
  }
  const LearnedSkill shock = skills.GetSkill(attack_skill_id);
  if (shock.level <= 0 || shock.entry == nullptr) {
    return 0;
  }
  return DamageBranchContext::LevelData(shock.entry, shock.level).damage();
}

int32_t GetJaguarDamageDummySkill(const int32_t skill_id) {
  switch (static_cast<SkillId>(skill_id)) {
    case SkillId::kWildHunter3SonicRoar1015:
      return SkillIdValue(SkillId::kWildHunter3SonicRoar16);
    case SkillId::kWildHunterSwipe1016:
      return SkillIdValue(SkillId::kWildHunterSwipe37);
    case SkillId::kWildHunter2DashNSlash1115:
    case SkillId::kWildHunter2DashNSlash1215:
      return SkillIdValue(SkillId::kWildHunter2DashNSlash16);
    case SkillId::kWildHunter4JaguarSoul:
      return SkillIdValue(SkillId::kWildHunter4ShockingCry);
    case SkillId::kWildHunter4JaguarRampage1255:
      return SkillIdValue(SkillId::kWildHunter4JaguarRampage56);
    case SkillId::kWildHunterSummonJaguar1007:
    case SkillId::kWildHunterSummonJaguar1008:
    case SkillId::kWildHunterSummonJaguar1009:
    case SkillId::kWildHunterSummonJaguar1010:
    case SkillId::kWildHunterSummonJaguar1011:
    case SkillId::kWildHunterSummonJaguar1012:
    case SkillId::kWildHunterSummonJaguar1013:
    case SkillId::kWildHunterSummonJaguar1014:
    case SkillId::kWildHunterSummonJaguar1015:
      return SkillIdValue(SkillId::kWildHunterSummonJaguar35);
    default:
      return skill_id;
  }
}

int32_t GetJaguarAttackDamage(const int32_t skill_id, const int32_t level) {
  const int32_t dummy = GetJaguarDamageDummySkill(skill_id);
  if (dummy == skill_id) {
    return 0;
  }
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(dummy);
  if (entry == nullptr) {
    // get_summoned_attack_damage 0xCDE9D0 gives a dummy Skill.wz lacks 100
    constexpr int32_t kMissingDummyDamage = 100;
    return kMissingDummyDamage;
  }
  return DamageBranchContext::LevelData(entry,
                                        std::min(entry->max_level(), level))
      .damage();
}

std::optional<int32_t> GetSummonedDirectLine(const int32_t skill_id,
                                             const int32_t init_damage) {
  if (IsSkill(skill_id, SkillId::kMageFirePoisonViralSlime)) {
    return init_damage;
  }
  return std::nullopt;
}

bool IsSelfDestructSummonedSkill(const int32_t skill_id) {
  return skill::IsSkillIn(kSelfDestructSummonedSkills, skill_id);
}

bool IsEarlyDieAttackSummonedSkill(const int32_t skill_id) {
  return IsSkill(skill_id, SkillId::kUnknownMechanic4Skill1011) ||
         IsSkill(skill_id, SkillId::kUnknownKanna2Skill10);
}

bool IsFlameElementalSummonedSkill(const int32_t skill_id) {
  return skill::IsSkillIn(kFlameElementalSkills, skill_id);
}

int32_t ApplySummonedMobRules(const wz::MobTemplate& mob,
                              const int32_t client_max_hp,
                              const int32_t skill_id, const int32_t line) {
  int32_t out = line;
  const int32_t fixed = GetMobFixedDamage(mob, client_max_hp);
  if (fixed > 0 && out > 0) {
    out = fixed;
  }
  return IsVulnerableTo(mob, skill_id) ? out : 0;
}

int32_t PDamageForSvM(const CalcDamageRandoms& randoms,
                      const CalcDamageUser& user, const CalcDamageSkill& skill,
                      const CalcDamageMob& mob, const CalcDamageAttack& attack,
                      const MDamageInput& extra,
                      const SummonedDamageInput& summoned) {
  if (const std::optional<int32_t> line =
          RunSummonedPrefix(randoms, user, skill, mob, attack, false)) {
    return *line;
  }
  const int32_t weapon_type = attack.weapon_type;
  const int32_t base_damage =
      Temporary(user, CharacterTemporaryStat::kSetBaseDamage);
  const int32_t life_tidal_extra =
      TemporaryExtra(user, CharacterTemporaryStat::kLifeTidal, 0);
  double damage = 0.0;
  if (base_damage > 0) {
    damage = static_cast<double>(base_damage);
  } else if (life_tidal_extra > 0 &&
             Temporary(user, CharacterTemporaryStat::kLifeTidal) ==
                 kSummonLifeTidalHpMode) {
    damage = static_cast<double>(
        CalcDamageByHP(life_tidal_extra, user, user.total_pad));
  } else {
    damage = static_cast<double>(
        CalcDamageByWT(weapon_type, user, user.total_pad, 0, skill.skill_id));
  }
  damage =
      damage * static_cast<double>(summoned.damage_rate) / util::kPercentDouble;
  damage = AdjustRandomDamage(damage, randoms[2],
                              GetMasteryConstByWT(weapon_type), attack.mastery);
  const int32_t level_damage = util::MulWrapped(
      util::MulWrapped(kLevelDamageScale, user.psd.lv2pdam_x), user.level);
  damage = static_cast<double>(level_damage) / util::kPercentDouble + damage +
           static_cast<double>(user.psd.pdam_r) * damage / util::kPercentDouble;
  const int32_t rate = GetSummonedDamageRate(user, skill, mob, attack, false);
  damage = damage + static_cast<double>(rate) * damage / util::kPercentDouble;
  damage = ApplySummonedElement(damage, user, skill, mob, 1.0);
  damage = ApplyGuidedBullet(user, extra, mob.mob_id, damage);
  const int32_t robot =
      util::AddWrapped(util::AddWrapped(GetRobotMasteryRate(user),
                                        GetSpiritLinkSummonRate(user)),
                       util::kPercent32);
  damage = static_cast<double>(robot) * damage / util::kPercentDouble;
  if (IsSkill(skill.skill_id, SkillId::kCannonShooter4MonkeyMilitia) ||
      IsSkill(skill.skill_id, SkillId::kUnknownCannonShooter4Skill11)) {
    damage = damage / static_cast<double>(std::max(summoned.lines, 1));
  }
  damage = ApplyBuckShot(user, skill, damage);
  damage = ApplyDamageMultiplier(user, AddStatToDamage(user, damage));
  damage = ApplySummonedMobZone(user, extra, damage);
  if (IsSkill(skill.skill_id, SkillId::kNightWalker4DarkOmen)) {
    damage = GetLevelDifferenceRate(util::SubWrapped(user.level, mob.level)) *
             damage;
  }
  damage = GetStarForceDamageRate(attack.star_force_class) * damage;
  const int32_t unknown55 = MobStatusValue(mob, MobStatFlag::kUnknown55);
  if (unknown55 != 0) {
    damage = damage * static_cast<double>(unknown55) / kUnknown55Divisor;
  }
  const int32_t line = util::TruncateToInt32(damage);
  return mob.job_fixed_damage ? mob.job_fixed_damage_value : line;
}

int32_t MDamageForSvM(const CalcDamageRandoms& randoms,
                      const CalcDamageUser& user, const CalcDamageSkill& skill,
                      const CalcDamageMob& mob, const CalcDamageAttack& attack,
                      const MDamageInput& extra,
                      const SummonedDamageInput& summoned) {
  if (const std::optional<int32_t> line =
          RunSummonedPrefix(randoms, user, skill, mob, attack, true)) {
    return *line;
  }
  const int32_t weapon_type = attack.weapon_type;
  const int32_t total_mad = AddElementalBlessingMad(user, user.total_mad);
  const int32_t base_damage =
      Temporary(user, CharacterTemporaryStat::kSetBaseDamage);
  double damage = base_damage > 0
                      ? static_cast<double>(base_damage)
                      : static_cast<double>(CalcDamageByWT(
                            weapon_type, user, 0, total_mad, skill.skill_id));
  damage =
      damage * static_cast<double>(summoned.damage_rate) / util::kPercentDouble;
  damage = static_cast<double>(GetAmplification(user)) * damage /
           util::kPercentDouble;
  damage =
      AdjustRandomDamage(damage, randoms[2], GetMasteryConstByWT(weapon_type),
                         GetMagicMastery(user, weapon_type));
  const int32_t level_damage = util::MulWrapped(
      util::MulWrapped(kLevelDamageScale, user.psd.lv2mdam_x), user.level);
  damage = static_cast<double>(level_damage) / util::kPercentDouble + damage +
           static_cast<double>(user.psd.mdam_r) * damage / util::kPercentDouble;
  const int32_t rate = GetSummonedDamageRate(user, skill, mob, attack, true);
  damage = damage + static_cast<double>(rate) * damage / util::kPercentDouble;
  damage = ApplySummonedElement(
      damage, user, skill, mob,
      1.0 - static_cast<double>(
                Temporary(user, CharacterTemporaryStat::kElementalReset)) /
                util::kPercentDouble);
  damage = ApplyGuidedBullet(user, extra, mob.mob_id, damage);
  damage = static_cast<double>(
               util::AddWrapped(GetRobotMasteryRate(user), util::kPercent32)) *
           damage / util::kPercentDouble;
  damage = AddStatToDamage(user, damage);
  damage = ApplyElementalDrain(user, damage);
  damage = ApplyDamageMultiplier(user, damage);
  damage = ApplySummonedMobZone(user, extra, damage);
  return util::TruncateToInt32(GetStarForceDamageRate(attack.star_force_class) *
                               damage);
}

}  // namespace lonems::game::combat
