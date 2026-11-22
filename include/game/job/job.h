#ifndef LONEMS_GAME_JOB_JOB_H_
#define LONEMS_GAME_JOB_JOB_H_

#include <cstdint>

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
  return static_cast<int32_t>(job);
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
  return job / 1000 == static_cast<int32_t>(race);
}

[[nodiscard]] bool IsExtendSpJob(int32_t job);
[[nodiscard]] bool IsZeroJob(int32_t job);
[[nodiscard]] bool IsDemonJob(int32_t job);
[[nodiscard]] bool IsDSlayerJob(int32_t job);
// CUser::Init 0x147FA54: a demon's or a dressed / undressed AB's, else 0
[[nodiscard]] int32_t GetDefaultWingItem(int32_t job, bool dressed);
[[nodiscard]] bool IsMichaelJob(int32_t job);
[[nodiscard]] bool IsAngelicBursterJob(int32_t job);
[[nodiscard]] bool IsXenonJob(int32_t job);
[[nodiscard]] bool IsKaiserJob(int32_t job);
[[nodiscard]] bool IsBeastTamerJob(int32_t job);
[[nodiscard]] bool IsMercedesJob(int32_t job);
[[nodiscard]] bool HasDefFaceAcc(int32_t job);
[[nodiscard]] bool IsBeginnerJob(int32_t job);
[[nodiscard]] bool IsEvanJob(int32_t job);
[[nodiscard]] bool IsDualJob(int32_t job);
[[nodiscard]] bool IsDualJobBorn(int32_t job, int32_t sub_job);
[[nodiscard]] bool IsAranJob(int32_t job);
[[nodiscard]] bool IsMage1Job(int32_t job);
[[nodiscard]] bool IsDAvengerJob(int32_t job);
[[nodiscard]] bool IsViperJob(int32_t job);
[[nodiscard]] bool IsKannaJob(int32_t job);
[[nodiscard]] bool IsLuminousJob(int32_t job);
// is_soulmaster_job 0x4A1060
[[nodiscard]] bool IsSoulMasterJob(int32_t job);
// get_job_category 0x5807A0: job % 1000 / 100, Luminous 2 and Xenon 4
[[nodiscard]] int32_t GetJobCategory(int32_t job);
[[nodiscard]] bool IsFlameWizardJob(int32_t job);
[[nodiscard]] int32_t GetJobLevel(int32_t job);
// Unlike GetJobLevel, every dual blade advancement counts one step
[[nodiscard]] int32_t GetJobLevelDetail(int32_t job);
[[nodiscard]] bool IsSkillNeedMasterLevel(int32_t skill_id);
// is_making_skill 0x5B1DB0: id / 1000000 == 92 and id % 10000 == 0
[[nodiscard]] bool IsMakingSkill(int32_t skill_id);
[[nodiscard]] bool IsMakingSkillRecipe(int32_t skill_id);

}  // namespace lonems::game::job

#endif  // LONEMS_GAME_JOB_JOB_H_
