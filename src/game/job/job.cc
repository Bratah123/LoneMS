#include "game/job/job.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>

#include "game/skill/skill_id.h"

namespace lonems::game::job {

namespace {

using skill::SkillId;

bool IsJobIn(const int32_t job, const std::span<const Job> jobs) {
  return std::ranges::contains(jobs, job, JobId);
}

bool IsJob(const int32_t job, const Job expected) {
  return job == JobId(expected);
}

// is_adventurer_warrior 0x63DB20
constexpr std::array<Job, 10> kAdventurerWarriorJobs = {
    Job::kSwordman,     Job::kFighter,   Job::kCrusader, Job::kHero,
    Job::kPage,         Job::kKnight,    Job::kPaladin,  Job::kSpearman,
    Job::kDragonKnight, Job::kDarkKnight};
// is_adventurer_mage 0x63DB70
constexpr std::array<Job, 10> kAdventurerMageJobs = {Job::kMagician,
                                                     Job::kWizardFirePoison,
                                                     Job::kMageFirePoison,
                                                     Job::kArchmageFirePoison,
                                                     Job::kWizardThunderCold,
                                                     Job::kMageThunderCold,
                                                     Job::kArchmageThunderCold,
                                                     Job::kCleric,
                                                     Job::kPriest,
                                                     Job::kBishop};

// is_adventurer_archor 0x4A10F0
constexpr std::array<Job, 7> kAdventurerArcherJobs = {
    Job::kArcher,      Job::kHunter, Job::kRanger,        Job::kBowMaster,
    Job::kCrossbowman, Job::kSniper, Job::kCrossbowMaster};

// is_adventurer_rogue 0x5B1550 (plus the dual blade line)
constexpr std::array<Job, 7> kAdventurerRogueJobs = {
    Job::kRogue, Job::kAssassin,    Job::kHermit,  Job::kNightLord,
    Job::kThief, Job::kThiefMaster, Job::kShadower};

// is_adventurer_pirate 0x63DBD0 (plus is_cannonshooter_job 0x63DAF0)
constexpr std::array<Job, 7> kAdventurerPirateJobs = {
    Job::kPirate,     Job::kInfighter, Job::kBuccaneer, Job::kViper,
    Job::kGunslinger, Job::kValkyrie,  Job::kCaptain};

bool IsAdventurerJob(const int32_t job) {
  return IsJobIn(job, kAdventurerWarriorJobs) ||
         IsJobIn(job, kAdventurerMageJobs) ||
         IsJobIn(job, kAdventurerArcherJobs) ||
         IsJobIn(job, kAdventurerRogueJobs) || IsJobLine(job, Job::kDual1) ||
         IsJobIn(job, kAdventurerPirateJobs) ||
         IsJobLine(job, Job::kCannonShooter2) ||
         IsJob(job, Job::kCannonShooter);
}

// is_ignore_master_level 0x5B1EA0: never mastered
constexpr auto kIgnoreMasterLevelSkills = std::to_array<SkillId>({
    SkillId::kHeroCombatMastery,
    SkillId::kDarkKnightRevengeOfTheEvilEye,
    SkillId::kArchmageFirePoisonBuffMastery1009,
    SkillId::kArchmageThunderColdBuffMastery1009,
    SkillId::kBishopBuffMastery1010,
    SkillId::kSniperMarksmanship,
    SkillId::kHermitExpertThrowingStarHandling,
    SkillId::kThiefMasterMesoMastery,
    SkillId::kDual5Sharpness,
    SkillId::kDual5ToxicVenom,
    SkillId::kViperPirateRevenge,
    SkillId::kViperDoubleDown,
    SkillId::kCaptainPirateRevenge,
    SkillId::kCaptainDoubleDown,
    SkillId::kCannonShooter4DoubleDown,
    SkillId::kCannonShooter4MonkeyMilitia,
    SkillId::kCannonShooter4HeroWill,
    SkillId::kAran4SuddenStrike,
    SkillId::kAran4BossReverseCombo,
    SkillId::kEvan10OnyxWill,
    SkillId::kMercedes4RollingMoonsault,
    SkillId::kMercedes4StaggeringStrikes,
    SkillId::kMercedes4HeroWill,
    SkillId::kWildHunter4WildInstinct,
    SkillId::kMechanic4DoubleDown,
    SkillId::kMichael4CombatMastery,
});

// is_added_sp_dual_and_zero_skill 0x5B1FA0: always use a master level
constexpr auto kAlwaysMasterLevelSkills = std::to_array<SkillId>({
    SkillId::kDual2SlashStorm,
    SkillId::kDual3FlyingAssaulter,
    SkillId::kDual4ShadowMeld,
    SkillId::kDual4MirrorImage,
    SkillId::kDual5BladeFury,
    SkillId::kDual5Thorns,
    SkillId::kZero1AirRiot,
    SkillId::kZero2AdvancedThrowingWeapon,
    SkillId::kZero2AdvancedSpinCutter,
    SkillId::kZero3AdvancedWheelWind,
    SkillId::kZero3GrandRollingCross,
    SkillId::kZero3AdvancedRollingAssault,
    SkillId::kZero4AdvancedEarthBreak,
    SkillId::kZero4AdvancedStormBreak,
});

// is_skill_need_master_level 0x5B2010: Evan skills read only at job level
// 9 or 10, plus these three
constexpr auto kEvanMasterLevelSkills = std::to_array<SkillId>({
    SkillId::kEvan3MagicGuard,
    SkillId::kEvan6CriticalMagic,
    SkillId::kEvan6MagicBooster,
});
constexpr SkillId kEvanNoMasterLevelSkill = SkillId::kEvan9HeroWill;
constexpr SkillId kNoMasterLevelSkill = SkillId::kKanna4ShadowboundHaku;
constexpr int32_t kSkillJobDivisor = 10000;
constexpr int32_t kSkillCategoryDivisor = 1000000;
// is_making_skill_recipe 0x5B1E10 / 92xx0000: making skills
constexpr int32_t kMakingSkillCategory = 92;
// is_common_skill 0x4A1160: skill job 8000 / 8001
constexpr int32_t kNoMasterLevelJob1 = 8000;
constexpr int32_t kNoMasterLevelJob2 = 8001;
// is_field_attack_obj_skill 0x5B1610: skill job 9500
constexpr int32_t kNoMasterLevelJob3 = 9500;
// is_beginner_job 0x471740, besides every job % 1000 == 0
constexpr std::array<Job, 13> kBeginnerJobs = {Job::kEvanJr,
                                               Job::kMercedesJr,
                                               Job::kPhantomJr,
                                               Job::kLuminousJr,
                                               Job::kHiddenJr,
                                               Job::kDSlayerJr,
                                               Job::kResHybridJr,
                                               Job::kHayatoJr,
                                               Job::kKannaJr,
                                               Job::kMichael0,
                                               Job::kKaiserJr,
                                               Job::kABursterJr,
                                               Job::kUnknownBeginner8001};
// is_zero_job 0x4A10C0
constexpr std::array<Job, 5> kZeroJobs = {
    Job::kZeroJr, Job::kZero1, Job::kZero2, Job::kZero3, Job::kZero4};
// get_job_level 0x4718E0: these first-advancement jobs are job level 1
constexpr std::array<Job, 3> kFirstLevelJobs = {Job::kCannonShooter,
                                                Job::kDAvenger, Job::kJett};
constexpr int32_t kRaceJobModulo = 1000;
constexpr int32_t kBranchJobModulo = 100;
constexpr int32_t kAdvancementModulo = 10;
constexpr int32_t kFourthJobLevel = 4;
constexpr int32_t kEvanMasterJobLevelLow = 9;
constexpr int32_t kEvanMasterJobLevelHigh = 10;
constexpr int32_t kEvanMaxJobLevel = 10;
constexpr int32_t kBeginnerJobLevel = 1;
constexpr int32_t kFirstJobLevel = 2;
constexpr int32_t kAdventurerMaxJobLevel = 4;
constexpr int32_t kSecondJobLevel = 2;
constexpr int32_t kThirdJobLevel = 3;
// get_correction_job_level 0xD03630 folds Evan's ten job levels into four
constexpr int32_t kEvanSecondJobLevelDetail = 2;
constexpr int32_t kEvanThirdJobLevelDetail = 6;
// get_job_level_detail 0x63DD40 counts every dual blade step up to 6
constexpr int32_t kDualMaxJobLevelDetail = 6;
constexpr int32_t kNoJobLevel = 0;
// is_dual_job_born 0x5B1520 sub job
constexpr int32_t kDualBladeSubJob = 1;

}  // namespace

// is_making_skill_recipe
bool IsMakingSkillRecipe(const int32_t skill_id) {
  if (skill_id / kSkillCategoryDivisor == kMakingSkillCategory &&
      skill_id % kSkillJobDivisor == 0) {
    return false;
  }
  const int32_t book = kSkillJobDivisor * (skill_id / kSkillJobDivisor);
  return book / kSkillCategoryDivisor == kMakingSkillCategory &&
         book % kSkillJobDivisor == 0;
}

// is_extendsp_job 0x63DC20: the predicates it chains, in the same order
bool IsExtendSpJob(const int32_t job) {
  return IsJob(job, Job::kNovice) || IsAdventurerJob(job) ||
         IsJobLine(job, Job::kJett2) || IsJob(job, Job::kJett) ||
         IsJobRace(job, JobRace::kSengoku) ||
         IsJobRace(job, JobRace::kCygnus) ||
         IsJobRace(job, JobRace::kResistance) || IsJobBranch(job, Job::kEvan) ||
         IsJob(job, Job::kEvanJr) || IsMercedesJob(job) ||
         IsJobBranch(job, Job::kPhantom) || IsJob(job, Job::kPhantomJr) ||
         IsJobRace(job, JobRace::kLeader) || IsJobBranch(job, Job::kLuminous) ||
         IsJob(job, Job::kLuminousJr) || IsJobRace(job, JobRace::kDragonborn) ||
         IsZeroJob(job) || IsJobBranch(job, Job::kHidden1) ||
         IsJob(job, Job::kHiddenJr) || IsJobBranch(job, Job::kAran) ||
         IsJob(job, Job::kLegend);
}

bool IsZeroJob(const int32_t job) { return IsJobIn(job, kZeroJobs); }

bool IsDemonJob(const int32_t job) {
  return IsJobBranch(job, Job::kDSlayer) || IsJob(job, Job::kDSlayerJr);
}

// is_dslayer_job 0x5B14C0, which leaves out the demon avenger
bool IsDSlayerJob(const int32_t job) {
  constexpr std::array kDSlayerJobs{Job::kDSlayer, Job::kDSlayer2,
                                    Job::kDSlayer3, Job::kDSlayer4,
                                    Job::kDSlayerJr};
  return IsJobIn(job, kDSlayerJobs);
}

int32_t GetDefaultWingItem(const int32_t job, const bool dressed) {
  // 0x147FA54: the beginner and the 4th jobs wear 5010085, the rest 5010084
  constexpr int32_t kDemonWingItem = 5010085;
  constexpr int32_t kDemonJobWingItem = 5010084;
  constexpr std::array kDemonWingJobs{Job::kDSlayerJr, Job::kDSlayer4,
                                      Job::kDAvenger4};
  // SetDressChangedState 0x1675CA0 sends 5010093 + dressed
  constexpr int32_t kAngelicBusterWingItem = 5010093;
  constexpr int32_t kAngelicBusterDressedWingItem = 5010094;
  if (IsAngelicBursterJob(job)) {
    return dressed ? kAngelicBusterDressedWingItem : kAngelicBusterWingItem;
  }
  if (!IsDemonJob(job)) {
    return 0;
  }
  return IsJobIn(job, kDemonWingJobs) ? kDemonWingItem : kDemonJobWingItem;
}

// is_michael_job 0x709B30
bool IsMichaelJob(const int32_t job) {
  return IsJobBranch(job, Job::kMichael1) || IsJob(job, Job::kMichael0);
}

// is_angelic_burster_job 0x4A84A0
bool IsAngelicBursterJob(const int32_t job) {
  return IsJobBranch(job, Job::kABurster1) || IsJob(job, Job::kABursterJr);
}

// CUserRemote::Init 0x1571810 reads the Kaiser hues for job / 100 == 61
bool IsKaiserJob(const int32_t job) {
  return IsJobBranch(job, Job::kKaiser1) || IsJob(job, Job::kKaiserJr);
}

bool IsXenonJob(const int32_t job) {
  return IsJobBranch(job, Job::kResHybrid) || IsJob(job, Job::kResHybridJr);
}

// is_beast_tamer_job 0x4A84D0: AvatarLook_Decode's ear and tail block
bool IsBeastTamerJob(const int32_t job) {
  return IsJobBranch(job, Job::kBeastTamer) || IsJob(job, Job::kBeastTamerJr);
}

// is_mercedes_job 0x5B1490
bool IsMercedesJob(const int32_t job) {
  return IsJobBranch(job, Job::kMercedes) || IsJob(job, Job::kMercedesJr);
}

// GW_CharacterStat::Decode 0x6C50D0 reads nDefFaceAcc only for these
bool HasDefFaceAcc(const int32_t job) {
  return IsDemonJob(job) || IsXenonJob(job) || IsBeastTamerJob(job);
}

bool IsBeginnerJob(const int32_t job) {
  return job % kRaceJobModulo == 0 || IsJobIn(job, kBeginnerJobs);
}

// is_evan_job 0x4717E0
bool IsEvanJob(const int32_t job) {
  return IsJobBranch(job, Job::kEvan) || IsJob(job, Job::kEvanJr);
}

bool IsDualJob(const int32_t job) { return IsJobLine(job, Job::kDual1); }

// is_dual_job_born 0x5B1520: an explorer with sub job 1
bool IsDualJobBorn(const int32_t job, const int32_t sub_job) {
  return IsJobRace(job, JobRace::kNormal) && sub_job == kDualBladeSubJob;
}

// is_aran_job 0x63DA70
bool IsAranJob(const int32_t job) {
  return IsJobBranch(job, Job::kAran) || IsJob(job, Job::kLegend);
}

// is_mage1_job 0x63D980: the three fire / poison advancements
bool IsMage1Job(const int32_t job) {
  return IsJob(job, Job::kWizardFirePoison) ||
         IsJob(job, Job::kMageFirePoison) ||
         IsJob(job, Job::kArchmageFirePoison);
}

// is_davenger_job 0x471810
bool IsDAvengerJob(const int32_t job) {
  constexpr std::array kDAvengerJobs{Job::kDAvenger, Job::kDAvenger2,
                                     Job::kDAvenger3, Job::kDAvenger4};
  return IsJobIn(job, kDAvengerJobs);
}

// is_viper_job 0x63DA10: the three brawler advancements
bool IsViperJob(const int32_t job) {
  constexpr std::array kViperJobs{Job::kInfighter, Job::kBuccaneer,
                                  Job::kViper};
  return IsJobIn(job, kViperJobs);
}

// is_kanna_job 0x5B15E0
bool IsKannaJob(const int32_t job) {
  return IsJobBranch(job, Job::kKanna) || IsJob(job, Job::kKannaJr);
}

// is_luminous_job 0x471860
bool IsLuminousJob(const int32_t job) {
  return IsJobBranch(job, Job::kLuminous) || IsJob(job, Job::kLuminousJr);
}

// is_flamewizard_job 0x89BB40
bool IsFlameWizardJob(const int32_t job) {
  constexpr std::array kFlameWizardJobs{Job::kFlameWizard, Job::kFlameWizard2,
                                        Job::kFlameWizard3, Job::kFlameWizard4};
  return IsJobIn(job, kFlameWizardJobs);
}

// get_job_level 0x4718E0: 1 for beginners, else 2 + grade
int32_t GetJobLevel(const int32_t job) {
  if (IsBeginnerJob(job) || job % kBranchJobModulo == 0 ||
      IsJobIn(job, kFirstLevelJobs)) {
    return kBeginnerJobLevel;
  }
  const int32_t advancement = job % kAdvancementModulo;
  const int32_t level =
      (IsDualJob(job) ? advancement / 2 : advancement) + kFirstJobLevel;
  if (level >= kFirstJobLevel &&
      (level <= kAdventurerMaxJobLevel ||
       (level <= kEvanMaxJobLevel && IsEvanJob(job)))) {
    return level;
  }
  return kNoJobLevel;
}

// get_job_level_detail 0x63DD40
int32_t GetJobLevelDetail(const int32_t job) {
  if (IsBeginnerJob(job) || job % kBranchJobModulo == 0 ||
      IsJobIn(job, kFirstLevelJobs)) {
    return kBeginnerJobLevel;
  }
  const int32_t level = (job % kAdvancementModulo) + kFirstJobLevel;
  if (IsDualJob(job) && level <= kDualMaxJobLevelDetail) {
    return level;
  }
  if (level <= kAdventurerMaxJobLevel ||
      (level <= kEvanMaxJobLevel && IsEvanJob(job))) {
    return level;
  }
  return kNoJobLevel;
}

// get_correction_job_level 0xD03630
int32_t GetCorrectionJobLevel(const int32_t job) {
  const int32_t detail = GetJobLevelDetail(job);
  if (IsDualJob(job)) {
    return detail < kDualMaxJobLevelDetail ? kThirdJobLevel : kFourthJobLevel;
  }
  if (IsEvanJob(job)) {
    if (detail >= kEvanMasterJobLevelLow) {
      return kFourthJobLevel;
    }
    if (detail >= kEvanThirdJobLevelDetail) {
      return kThirdJobLevel;
    }
    return detail >= kEvanSecondJobLevelDetail ? kSecondJobLevel
                                               : kBeginnerJobLevel;
  }
  return std::clamp(detail, kBeginnerJobLevel, kFourthJobLevel);
}

// is_skill_need_master_level 0x5B2010. Decode reads a master level if true
bool IsSkillNeedMasterLevel(const int32_t skill_id) {
  const int32_t job = skill_id / kSkillJobDivisor;
  const auto id = static_cast<SkillId>(skill_id);
  if (std::ranges::contains(kIgnoreMasterLevelSkills, id) ||
      (skill_id / kSkillCategoryDivisor == kMakingSkillCategory &&
       skill_id % kSkillJobDivisor == 0) ||
      IsMakingSkillRecipe(skill_id) || job == kNoMasterLevelJob1 ||
      job == kNoMasterLevelJob2) {
    return false;
  }
  if (IsBeginnerJob(job) || (skill_id > 0 && job == kNoMasterLevelJob3) ||
      id == kNoMasterLevelSkill || IsBeastTamerJob(job)) {
    return false;
  }
  const int32_t job_level = GetJobLevel(job);
  if (IsEvanJob(job)) {
    return id != kEvanNoMasterLevelSkill &&
           (job_level == kEvanMasterJobLevelLow ||
            job_level == kEvanMasterJobLevelHigh ||
            std::ranges::contains(kEvanMasterLevelSkills, id));
  }
  return std::ranges::contains(kAlwaysMasterLevelSkills, id) ||
         (job_level == kFourthJobLevel && !IsZeroJob(job));
}

}  // namespace lonems::game::job
