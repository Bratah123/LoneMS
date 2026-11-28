#ifndef LONEMS_GAME_JOB_JOB_H_
#define LONEMS_GAME_JOB_JOB_H_

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <utility>

namespace lonems::game::job {

inline constexpr int32_t kJobRaceDivisor = 1000;
inline constexpr int32_t kJobBranchDivisor = 100;

enum class Job : int16_t {
  kNovice = 0,
  kSwordman = 100,
  kFighter = 110,
  kCrusader = 111,
  kHero = 112,
  kPage = 120,
  kKnight = 121,
  kPaladin = 122,
  kSpearman = 130,
  kDragonKnight = 131,
  kDarkKnight = 132,
  kMagician = 200,
  kWizardFirePoison = 210,
  kMageFirePoison = 211,
  kArchmageFirePoison = 212,
  kWizardThunderCold = 220,
  kMageThunderCold = 221,
  kArchmageThunderCold = 222,
  kCleric = 230,
  kPriest = 231,
  kBishop = 232,
  kArcher = 300,
  kHunter = 310,
  kRanger = 311,
  kBowMaster = 312,
  kCrossbowman = 320,
  kSniper = 321,
  kCrossbowMaster = 322,
  kRogue = 400,
  kAssassin = 410,
  kHermit = 411,
  kNightLord = 412,
  kThief = 420,
  kThiefMaster = 421,
  kShadower = 422,
  kDual1 = 430,
  kDual2 = 431,
  kDual3 = 432,
  kDual4 = 433,
  kDual5 = 434,
  kPirate = 500,
  kCannonShooter = 501,
  kInfighter = 510,
  kBuccaneer = 511,
  kViper = 512,
  kGunslinger = 520,
  kValkyrie = 521,
  kCaptain = 522,
  kCannonShooter2 = 530,
  kCannonShooter3 = 531,
  kCannonShooter4 = 532,
  kManager = 800,
  kAdmin = 900,
  kNoblesse = 1000,
  kSoulFighter = 1100,
  kSoulFighter2 = 1110,
  kSoulFighter3 = 1111,
  kSoulFighter4 = 1112,
  kFlameWizard = 1200,
  kFlameWizard2 = 1210,
  kFlameWizard3 = 1211,
  kFlameWizard4 = 1212,
  kWindBreaker = 1300,
  kWindBreaker2 = 1310,
  kWindBreaker3 = 1311,
  kWindBreaker4 = 1312,
  kNightWalker = 1400,
  kNightWalker2 = 1410,
  kNightWalker3 = 1411,
  kNightWalker4 = 1412,
  kStriker = 1500,
  kStriker2 = 1510,
  kStriker3 = 1511,
  kStriker4 = 1512,
  kLegend = 2000,
  kEvanJr = 2001,
  kMercedesJr = 2002,
  kPhantomJr = 2003,
  kLuminousJr = 2004,
  kHiddenJr = 2005,
  kAran = 2100,
  kAran2 = 2110,
  kAran3 = 2111,
  kAran4 = 2112,
  kEvan = 2200,
  kEvan2 = 2210,
  kEvan3 = 2211,
  kEvan4 = 2212,
  kEvan5 = 2213,
  kEvan6 = 2214,
  kEvan7 = 2215,
  kEvan8 = 2216,
  kEvan9 = 2217,
  kEvan10 = 2218,
  kMercedes = 2300,
  kMercedes2 = 2310,
  kMercedes3 = 2311,
  kMercedes4 = 2312,
  kPhantom = 2400,
  kPhantom2 = 2410,
  kPhantom3 = 2411,
  kPhantom4 = 2412,
  kHidden1 = 2500,
  kHidden2 = 2510,
  kHidden3 = 2511,
  kHidden4 = 2512,
  kLuminous = 2700,
  kLuminous2 = 2710,
  kLuminous3 = 2711,
  kLuminous4 = 2712,
  kCitizen = 3000,
  kDSlayerJr = 3001,
  kResHybridJr = 3002,
  kDSlayer = 3100,
  kDAvenger = 3101,
  kDSlayer2 = 3110,
  kDSlayer3 = 3111,
  kDSlayer4 = 3112,
  kDAvenger2 = 3120,
  kDAvenger3 = 3121,
  kDAvenger4 = 3122,
  kBMage = 3200,
  kBMage2 = 3210,
  kBMage3 = 3211,
  kBMage4 = 3212,
  kWildHunter = 3300,
  kWildHunter2 = 3310,
  kWildHunter3 = 3311,
  kWildHunter4 = 3312,
  kMechanic = 3500,
  kMechanic2 = 3510,
  kMechanic3 = 3511,
  kMechanic4 = 3512,
  kResHybrid = 3600,
  kResHybrid2 = 3610,
  kResHybrid3 = 3611,
  kResHybrid4 = 3612,
  kMichael0 = 5000,
  kMichael1 = 5100,
  kMichael2 = 5110,
  kMichael3 = 5111,
  kMichael4 = 5112,
  kKaiserJr = 6000,
  kABursterJr = 6001,
  kKaiser1 = 6100,
  kKaiser2 = 6110,
  kKaiser3 = 6111,
  kKaiser4 = 6112,
  kABurster1 = 6500,
  kABurster2 = 6510,
  kABurster3 = 6511,
  kABurster4 = 6512,
  kZeroJr = 10000,
  kZero1 = 10100,
  kZero2 = 10110,
  kZero3 = 10111,
  kZero4 = 10112,
  kNorpgShiningStar = 30000,
  // GMS-only jobs (no KMST JOB_*): names from String.wz bookName
  kJett = 508,
  kJett2 = 570,
  kJett3 = 571,
  kJett4 = 572,
  kHayatoJr = 4001,
  kKannaJr = 4002,
  kHayato = 4100,
  kHayato2 = 4110,
  kHayato3 = 4111,
  kHayato4 = 4112,
  kKanna = 4200,
  kKanna2 = 4210,
  kKanna3 = 4211,
  kKanna4 = 4212,
  kBeastTamerJr = 11000,
  kBeastTamer = 11200,
  kBeastTamer2 = 11210,
  kBeastTamer3 = 11211,
  kBeastTamer4 = 11212,
  // is_beginner_job 0x471740 is true. Skill.wz/8001.img has no job name
  kUnknownBeginner8001 = 8001,
};

// KMST JOB_RACE_* (job / 1000). kSengoku and kBeastTamer are GMS-only
enum class JobRace : int16_t {
  kNormal = 0,
  kCygnus = 1,
  kThird = 2,
  kResistance = 3,
  kSengoku = 4,
  kLeader = 5,
  kDragonborn = 6,
  kZero = 10,
  kBeastTamer = 11,
  kNorpgShiningStar = 30,
};

// KMST RACE_SELECT_* 17 to 20 are GMS-only, named
// from the job get_beginner_job_from_race 0x9CD260 gives them
enum class Race : int32_t {
  kShiningStar = -1,
  kResistance = 0,
  kNormal = 1,
  kCygnus = 2,
  kAran = 3,
  kEvan = 4,
  kMercedes = 5,
  kDSlayer = 6,
  kPhantom = 7,
  kDual = 8,
  kMichael = 9,
  kLuminous = 10,
  kKaiser = 11,
  kAngelicBurster = 12,
  kCannon = 13,
  kXenon = 14,
  kZero = 15,
  kHidden = 16,
  kJett = 17,
  kHayato = 18,
  kKanna = 19,
  kBeastTamer = 20,
};

[[nodiscard]] constexpr int32_t JobId(const Job job) {
  return std::to_underlying(job);
}

// job / 100: every advancement of one branch (Evan 22, Mercedes 23, ...)
[[nodiscard]] constexpr bool IsJobBranch(const int32_t job, const Job first) {
  return job / 100 == JobId(first) / 100;
}

// job / 10: one advancement line (dual blade 43x, cannon shooter 53x, ...)
[[nodiscard]] constexpr bool IsJobLine(const int32_t job, const Job first) {
  return job / 10 == JobId(first) / 10;
}

// is_cannonshooter_job 0x63DAF0
[[nodiscard]] constexpr bool IsCannonShooterJob(const int32_t job) {
  return IsJobLine(job, Job::kCannonShooter2) ||
         job == JobId(Job::kCannonShooter);
}

[[nodiscard]] constexpr bool IsJobRace(const int32_t job, const JobRace race) {
  return job / 1000 == std::to_underlying(race);
}

namespace detail {

[[nodiscard]] constexpr bool IsJobIn(const int32_t job,
                                     const std::span<const Job> jobs) {
  return std::ranges::contains(jobs, job, JobId);
}

[[nodiscard]] constexpr bool IsJob(const int32_t job, const Job expected) {
  return job == JobId(expected);
}

// is_adventurer_warrior 0x63DB20
inline constexpr std::array<Job, 10> kAdventurerWarriorJobs = {
    Job::kSwordman,     Job::kFighter,   Job::kCrusader, Job::kHero,
    Job::kPage,         Job::kKnight,    Job::kPaladin,  Job::kSpearman,
    Job::kDragonKnight, Job::kDarkKnight};
// is_adventurer_mage 0x63DB70
inline constexpr std::array<Job, 10> kAdventurerMageJobs = {
    Job::kMagician,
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
inline constexpr std::array<Job, 7> kAdventurerArcherJobs = {
    Job::kArcher,      Job::kHunter, Job::kRanger,        Job::kBowMaster,
    Job::kCrossbowman, Job::kSniper, Job::kCrossbowMaster};
// is_adventurer_rogue 0x5B1550 (plus the dual blade line)
inline constexpr std::array<Job, 7> kAdventurerRogueJobs = {
    Job::kRogue, Job::kAssassin,    Job::kHermit,  Job::kNightLord,
    Job::kThief, Job::kThiefMaster, Job::kShadower};
// is_adventurer_pirate 0x63DBD0 (plus is_cannonshooter_job 0x63DAF0)
inline constexpr std::array<Job, 7> kAdventurerPirateJobs = {
    Job::kPirate,     Job::kInfighter, Job::kBuccaneer, Job::kViper,
    Job::kGunslinger, Job::kValkyrie,  Job::kCaptain};
// is_beginner_job 0x471740, besides every job % 1000 == 0
inline constexpr std::array<Job, 13> kBeginnerJobs = {
    Job::kEvanJr,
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
inline constexpr std::array<Job, 5> kZeroJobs = {
    Job::kZeroJr, Job::kZero1, Job::kZero2, Job::kZero3, Job::kZero4};
// get_job_level 0x4718E0: these first-advancement jobs are job level 1
inline constexpr std::array<Job, 3> kFirstLevelJobs = {
    Job::kCannonShooter, Job::kDAvenger, Job::kJett};
inline constexpr int32_t kRaceJobModulo = 1000;
inline constexpr int32_t kBranchJobModulo = 100;
inline constexpr int32_t kAdvancementModulo = 10;
inline constexpr int32_t kEvanMaxJobLevel = 10;
inline constexpr int32_t kBeginnerJobLevel = 1;
inline constexpr int32_t kFirstJobLevel = 2;
inline constexpr int32_t kAdventurerMaxJobLevel = 4;
// get_job_level_detail 0x63DD40 counts every dual blade step up to 6
inline constexpr int32_t kDualMaxJobLevelDetail = 6;
inline constexpr int32_t kNoJobLevel = 0;
// is_dual_job_born 0x5B1520 sub job
inline constexpr int32_t kDualBladeSubJob = 1;
inline constexpr int32_t kSkillJobDivisor = 10000;
inline constexpr int32_t kSkillCategoryDivisor = 1000000;
// is_making_skill_recipe 0x5B1E10 / 92xx0000: making skills
inline constexpr int32_t kMakingSkillCategory = 92;

[[nodiscard]] constexpr bool IsAdventurerJob(const int32_t job) {
  return IsJobIn(job, kAdventurerWarriorJobs) ||
         IsJobIn(job, kAdventurerMageJobs) ||
         IsJobIn(job, kAdventurerArcherJobs) ||
         IsJobIn(job, kAdventurerRogueJobs) || IsJobLine(job, Job::kDual1) ||
         IsJobIn(job, kAdventurerPirateJobs) ||
         IsJobLine(job, Job::kCannonShooter2) ||
         IsJob(job, Job::kCannonShooter);
}

}  // namespace detail

// is_zero_job 0x4A10C0
[[nodiscard]] constexpr bool IsZeroJob(const int32_t job) {
  return detail::IsJobIn(job, detail::kZeroJobs);
}

// is_mercedes_job 0x5B1490
[[nodiscard]] constexpr bool IsMercedesJob(const int32_t job) {
  return IsJobBranch(job, Job::kMercedes) ||
         detail::IsJob(job, Job::kMercedesJr);
}

// is_extendsp_job 0x63DC20: the predicates it chains, in the same order
[[nodiscard]] constexpr bool IsExtendSpJob(const int32_t job) {
  using detail::IsJob;
  return IsJob(job, Job::kNovice) || detail::IsAdventurerJob(job) ||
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

[[nodiscard]] constexpr bool IsDemonJob(const int32_t job) {
  return IsJobBranch(job, Job::kDSlayer) || detail::IsJob(job, Job::kDSlayerJr);
}

// is_dslayer_job 0x5B14C0, which leaves out the demon avenger
[[nodiscard]] constexpr bool IsDSlayerJob(const int32_t job) {
  constexpr std::array kDSlayerJobs{Job::kDSlayer, Job::kDSlayer2,
                                    Job::kDSlayer3, Job::kDSlayer4,
                                    Job::kDSlayerJr};
  return detail::IsJobIn(job, kDSlayerJobs);
}

// is_michael_job 0x709B30
[[nodiscard]] constexpr bool IsMichaelJob(const int32_t job) {
  return IsJobBranch(job, Job::kMichael1) || detail::IsJob(job, Job::kMichael0);
}

// is_angelic_burster_job 0x4A84A0
[[nodiscard]] constexpr bool IsAngelicBursterJob(const int32_t job) {
  return IsJobBranch(job, Job::kABurster1) ||
         detail::IsJob(job, Job::kABursterJr);
}

// CUser::Init 0x147FA54: a demon's or a dressed / undressed AB's, else 0
[[nodiscard]] constexpr int32_t GetDefaultWingItem(const int32_t job,
                                                   const bool dressed) {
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
  return detail::IsJobIn(job, kDemonWingJobs) ? kDemonWingItem
                                              : kDemonJobWingItem;
}

// CUserRemote::Init 0x1571810 reads the Kaiser hues for job / 100 == 61
[[nodiscard]] constexpr bool IsKaiserJob(const int32_t job) {
  return IsJobBranch(job, Job::kKaiser1) || detail::IsJob(job, Job::kKaiserJr);
}

// is_res_hybrid_job 0x63DAC0
[[nodiscard]] constexpr bool IsXenonJob(const int32_t job) {
  return IsJobBranch(job, Job::kResHybrid) ||
         detail::IsJob(job, Job::kResHybridJr);
}

// is_beast_tamer_job 0x4A84D0: AvatarLook_Decode's ear and tail block
[[nodiscard]] constexpr bool IsBeastTamerJob(const int32_t job) {
  return IsJobBranch(job, Job::kBeastTamer) ||
         detail::IsJob(job, Job::kBeastTamerJr);
}

// GW_CharacterStat::Decode 0x6C50D0 reads nDefFaceAcc only for these
[[nodiscard]] constexpr bool HasDefFaceAcc(const int32_t job) {
  return IsDemonJob(job) || IsXenonJob(job) || IsBeastTamerJob(job);
}

// is_beginner_job 0x471740
[[nodiscard]] constexpr bool IsBeginnerJob(const int32_t job) {
  return job % detail::kRaceJobModulo == 0 ||
         detail::IsJobIn(job, detail::kBeginnerJobs);
}

// is_evan_job 0x4717E0
[[nodiscard]] constexpr bool IsEvanJob(const int32_t job) {
  return IsJobBranch(job, Job::kEvan) || detail::IsJob(job, Job::kEvanJr);
}

// is_dual_job 0x4718C0
[[nodiscard]] constexpr bool IsDualJob(const int32_t job) {
  return IsJobLine(job, Job::kDual1);
}

// is_dual_job_born 0x5B1520: an explorer with sub job 1
[[nodiscard]] constexpr bool IsDualJobBorn(const int32_t job,
                                           const int32_t sub_job) {
  return IsJobRace(job, JobRace::kNormal) &&
         sub_job == detail::kDualBladeSubJob;
}

// is_aran_job 0x63DA70
[[nodiscard]] constexpr bool IsAranJob(const int32_t job) {
  return IsJobBranch(job, Job::kAran) || detail::IsJob(job, Job::kLegend);
}

// is_mage1_job 0x63D980: the three fire / poison advancements
[[nodiscard]] constexpr bool IsMage1Job(const int32_t job) {
  return detail::IsJob(job, Job::kWizardFirePoison) ||
         detail::IsJob(job, Job::kMageFirePoison) ||
         detail::IsJob(job, Job::kArchmageFirePoison);
}

// is_paladin_job 0x63D930: the three page advancements
[[nodiscard]] constexpr bool IsPaladinJob(const int32_t job) {
  return detail::IsJob(job, Job::kPage) || detail::IsJob(job, Job::kKnight) ||
         detail::IsJob(job, Job::kPaladin);
}

// is_crossbow_job 0x4A1030: the three crossbowman advancements
[[nodiscard]] constexpr bool IsCrossbowJob(const int32_t job) {
  return detail::IsJob(job, Job::kCrossbowman) ||
         detail::IsJob(job, Job::kSniper) ||
         detail::IsJob(job, Job::kCrossbowMaster);
}

// is_shadower_job 0x5B1460: the three bandit advancements
[[nodiscard]] constexpr bool IsShadowerJob(const int32_t job) {
  return detail::IsJob(job, Job::kThief) ||
         detail::IsJob(job, Job::kThiefMaster) ||
         detail::IsJob(job, Job::kShadower);
}

// is_davenger_job 0x471810
[[nodiscard]] constexpr bool IsDAvengerJob(const int32_t job) {
  constexpr std::array kDAvengerJobs{Job::kDAvenger, Job::kDAvenger2,
                                     Job::kDAvenger3, Job::kDAvenger4};
  return detail::IsJobIn(job, kDAvengerJobs);
}

// is_viper_job 0x63DA10: the three brawler advancements
[[nodiscard]] constexpr bool IsViperJob(const int32_t job) {
  constexpr std::array kViperJobs{Job::kInfighter, Job::kBuccaneer,
                                  Job::kViper};
  return detail::IsJobIn(job, kViperJobs);
}

// Job_IsJett 0x5B15B0
[[nodiscard]] constexpr bool IsJettJob(const int32_t job) {
  return IsJobLine(job, Job::kJett2) || detail::IsJob(job, Job::kJett);
}

// is_phantom_job 0x5B14F0
[[nodiscard]] constexpr bool IsPhantomJob(const int32_t job) {
  return IsJobBranch(job, Job::kPhantom) || detail::IsJob(job, Job::kPhantomJr);
}

// 0x709B60, misnamed is_res_warrior_job in the IDB: job / 100 == 41 or 4001
[[nodiscard]] constexpr bool IsHayatoJob(const int32_t job) {
  return IsJobBranch(job, Job::kHayato) || detail::IsJob(job, Job::kHayatoJr);
}

// is_kanna_job 0x5B15E0
[[nodiscard]] constexpr bool IsKannaJob(const int32_t job) {
  return IsJobBranch(job, Job::kKanna) || detail::IsJob(job, Job::kKannaJr);
}

// is_luminous_job 0x471860
[[nodiscard]] constexpr bool IsLuminousJob(const int32_t job) {
  return IsJobBranch(job, Job::kLuminous) ||
         detail::IsJob(job, Job::kLuminousJr);
}

// is_soulmaster_job 0x4A1060
[[nodiscard]] constexpr bool IsSoulMasterJob(const int32_t job) {
  constexpr std::array kSoulMasterJobs{Job::kSoulFighter, Job::kSoulFighter2,
                                       Job::kSoulFighter3, Job::kSoulFighter4};
  return detail::IsJobIn(job, kSoulMasterJobs);
}

// get_job_category 0x5807A0: job % 1000 / 100, Luminous 2 and Xenon 4
[[nodiscard]] constexpr int32_t GetJobCategory(const int32_t job) {
  constexpr int32_t kLuminousCategory = 2;
  constexpr int32_t kResHybridCategory = 4;
  if (IsJobBranch(job, Job::kLuminous)) {
    return kLuminousCategory;
  }
  if (IsJobBranch(job, Job::kResHybrid)) {
    return kResHybridCategory;
  }
  return job % detail::kRaceJobModulo / detail::kBranchJobModulo;
}

// is_flamewizard_job 0x89BB40
[[nodiscard]] constexpr bool IsFlameWizardJob(const int32_t job) {
  constexpr std::array kFlameWizardJobs{Job::kFlameWizard, Job::kFlameWizard2,
                                        Job::kFlameWizard3, Job::kFlameWizard4};
  return detail::IsJobIn(job, kFlameWizardJobs);
}

// get_job_level 0x4718E0: 1 for beginners, else 2 + grade
[[nodiscard]] constexpr int32_t GetJobLevel(const int32_t job) {
  if (IsBeginnerJob(job) || job % detail::kBranchJobModulo == 0 ||
      detail::IsJobIn(job, detail::kFirstLevelJobs)) {
    return detail::kBeginnerJobLevel;
  }
  const int32_t advancement = job % detail::kAdvancementModulo;
  const int32_t level =
      (IsDualJob(job) ? advancement / 2 : advancement) + detail::kFirstJobLevel;
  if (level >= detail::kFirstJobLevel &&
      (level <= detail::kAdventurerMaxJobLevel ||
       (level <= detail::kEvanMaxJobLevel && IsEvanJob(job)))) {
    return level;
  }
  return detail::kNoJobLevel;
}

// get_job_level_detail 0x63DD40. Every dual blade advancement counts one step
[[nodiscard]] constexpr int32_t GetJobLevelDetail(const int32_t job) {
  if (IsBeginnerJob(job) || job % detail::kBranchJobModulo == 0 ||
      detail::IsJobIn(job, detail::kFirstLevelJobs)) {
    return detail::kBeginnerJobLevel;
  }
  const int32_t level =
      (job % detail::kAdvancementModulo) + detail::kFirstJobLevel;
  if (IsDualJob(job)) {
    if (level < detail::kFirstJobLevel) {
      return detail::kNoJobLevel;
    }
    if (level <= detail::kDualMaxJobLevelDetail) {
      return level;
    }
  }
  if (level >= detail::kFirstJobLevel &&
      (level <= detail::kAdventurerMaxJobLevel ||
       (level <= detail::kEvanMaxJobLevel && IsEvanJob(job)))) {
    return level;
  }
  return detail::kNoJobLevel;
}

[[nodiscard]] bool IsSkillNeedMasterLevel(int32_t skill_id);

// is_making_skill 0x5B1DB0: id / 1000000 == 92 and id % 10000 == 0
[[nodiscard]] constexpr bool IsMakingSkill(const int32_t skill_id) {
  return skill_id / detail::kSkillCategoryDivisor ==
             detail::kMakingSkillCategory &&
         skill_id % detail::kSkillJobDivisor == 0;
}

// is_making_skill_recipe 0x5B1E10
[[nodiscard]] constexpr bool IsMakingSkillRecipe(const int32_t skill_id) {
  return !IsMakingSkill(skill_id) &&
         IsMakingSkill(detail::kSkillJobDivisor *
                       (skill_id / detail::kSkillJobDivisor));
}

}  // namespace lonems::game::job

#endif  // LONEMS_GAME_JOB_JOB_H_
