#include "game/character/level.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>

#include "game/character/character_stat.h"
#include "game/constants/character/level_constants.h"
#include "game/constants/skill/combat_constants.h"
#include "game/job/job.h"

namespace lonems::game::character {

namespace {

// NEXTLEVEL::NEXTLEVEL 0xD00A10: the nine levels it writes as constants
constexpr std::array<int64_t, 9> kFirstLevelExp = {15,  34,  57,  92,  135,
                                                   372, 560, 840, 1242};

struct NextLevelSegment {
  int32_t first = 0;
  int32_t last = 0;
  double rate = 1.0;
};

// NEXTLEVEL::NEXTLEVEL 0xD00A10 rates (dbl_1AF9268, dbl_1B0AD80, ...)
constexpr std::array<NextLevelSegment, 11> kNextLevelSegments = {{
    {.first = 10, .last = 14, .rate = 1.0},
    {.first = 15, .last = 29, .rate = 1.2},
    {.first = 30, .last = 34, .rate = 1.0},
    {.first = 35, .last = 39, .rate = 1.2},
    {.first = 40, .last = 59, .rate = 1.08},
    {.first = 60, .last = 64, .rate = 1.0},
    {.first = 65, .last = 74, .rate = 1.08},
    {.first = 75, .last = 99, .rate = 1.07},
    {.first = 100, .last = 104, .rate = 1.0},
    {.first = 105, .last = 159, .rate = 1.07},
    {.first = 160, .last = 199, .rate = 1.06},
}};

// NEXTLEVEL::NEXTLEVEL 0xD00A10 doubles the step into each decade from 200
constexpr double kDecadeStepRate = 2.0;

struct DecadeSegment {
  int32_t first = 0;
  double rate = 1.0;
};

// NEXTLEVEL::NEXTLEVEL 0xD00A10 from level 200, ten levels per rate
constexpr std::array<DecadeSegment, 5> kDecadeSegments = {{
    {.first = 200, .rate = 1.2},
    {.first = 210, .rate = 1.06},
    {.first = 220, .rate = 1.04},
    {.first = 230, .rate = 1.02},
    {.first = 240, .rate = 1.01},
}};
constexpr int32_t kLevelsPerDecade = 10;

constexpr size_t kNextLevelTableSize = kMaxLevel + 1;

constexpr int64_t Grow(const int64_t previous, const double rate) {
  return static_cast<int64_t>(static_cast<double>(previous) * rate);
}

// The client truncates every step to an integer, so the table repeats it
constexpr std::array<int64_t, kNextLevelTableSize> MakeNextLevelTable() {
  std::array<int64_t, kNextLevelTableSize> table{};
  for (size_t level = 1; level <= kFirstLevelExp.size(); ++level) {
    table[level] = kFirstLevelExp[level - 1];
  }
  for (const NextLevelSegment& segment : kNextLevelSegments) {
    for (int32_t level = segment.first; level <= segment.last; ++level) {
      table[level] = Grow(table[level - 1], segment.rate);
    }
  }
  for (const DecadeSegment& decade : kDecadeSegments) {
    const int32_t first = decade.first;
    if (first == kDecadeSegments.front().first) {
      table[first] = Grow(table[first - 1], kDecadeStepRate);
    } else {
      table[first] =
          static_cast<int64_t>(static_cast<double>(table[first - 1]) *
                               decade.rate * kDecadeStepRate);
    }
    for (int32_t level = first + 1; level < first + kLevelsPerDecade; ++level) {
      table[level] = Grow(table[level - 1], decade.rate);
    }
  }
  return table;
}

constexpr std::array<int64_t, kNextLevelTableSize> kNextLevelExp =
    MakeNextLevelTable();
static_assert(kNextLevelExp[10] == 1242);
static_assert(kNextLevelExp[200] == 2 * kNextLevelExp[199]);
static_assert(kNextLevelExp[249] == 650'378'595'225);
static_assert(kNextLevelExp[kMaxLevel] == 0);

// is_no_mana_job 0xD01200 job lines (job / 100)
constexpr std::array<job::Job, 3> kNoManaBranches = {
    job::Job::kDSlayer, job::Job::kABurster1, job::Job::kKanna};
// is_no_mana_job 0xD01200 single jobs
constexpr std::array<job::Job, 8> kNoManaJobs = {
    job::Job::kDSlayerJr, job::Job::kABursterJr, job::Job::kZeroJr,
    job::Job::kZero1,     job::Job::kZero2,      job::Job::kZero3,
    job::Job::kZero4,     job::Job::kKannaJr};

// CanIncMHPorMMP 0x12C9870 level
constexpr int32_t kIncMhpMinLevel = 20;

// The class digit of a job (job % 1000 / 100)
constexpr int32_t kRaceModulo = 1000;
constexpr int32_t kBranchDivisor = 100;
enum class JobCategory : int8_t {
  kBeginner = 0,
  kWarrior = 1,
  kMagician = 2,
  kArcher = 3,
  kThief = 4,
  kPirate = 5,
};

bool IsBranchOrJob(const int32_t job, const job::Job branch,
                   const job::Job junior) {
  return job::IsJobBranch(job, branch) || job == job::JobId(junior);
}

constants::LevelUpHpMp GetLevelUpHpMp(const int32_t job) {
  if (job::IsJobLine(job, job::Job::kCannonShooter2) ||
      job == job::JobId(job::Job::kCannonShooter) ||
      job::IsBeastTamerJob(job)) {
    return constants::kCannonGain;
  }
  if (job::IsJobLine(job, job::Job::kJett2) ||
      job == job::JobId(job::Job::kJett)) {
    return constants::kJettGain;
  }
  if (IsBranchOrJob(job, job::Job::kLuminous, job::Job::kLuminousJr)) {
    return constants::kLuminousGain;
  }
  if (IsBranchOrJob(job, job::Job::kAran, job::Job::kLegend)) {
    return constants::kAranGain;
  }
  if (job::IsEvanJob(job)) {
    return constants::kEvanGain;
  }
  if (job::IsMercedesJob(job) ||
      IsBranchOrJob(job, job::Job::kPhantom, job::Job::kPhantomJr) ||
      job::IsJobBranch(job, job::Job::kWildHunter) || job::IsXenonJob(job)) {
    return constants::kArcherThiefGain;
  }
  if (job::IsJobBranch(job, job::Job::kBMage)) {
    return constants::kBattleMageGain;
  }
  if (job::IsJobBranch(job, job::Job::kMechanic)) {
    return constants::kPirateGain;
  }
  if (job::IsDAvengerJob(job)) {
    return constants::kDemonAvengerGain;
  }
  if (job::IsDemonJob(job)) {
    return constants::kDemonSlayerGain;
  }
  if (IsBranchOrJob(job, job::Job::kABurster1, job::Job::kABursterJr)) {
    return constants::kAngelicBusterGain;
  }
  if (job::IsZeroJob(job)) {
    return constants::kZeroGain;
  }
  if (IsBranchOrJob(job, job::Job::kHayato, job::Job::kHayatoJr)) {
    return constants::kHayatoGain;
  }
  if (IsBranchOrJob(job, job::Job::kKanna, job::Job::kKannaJr)) {
    return constants::kKannaGain;
  }
  switch (static_cast<JobCategory>(job % kRaceModulo / kBranchDivisor)) {
    case JobCategory::kWarrior:
      return constants::kWarriorGain;
    case JobCategory::kMagician:
      return constants::kMagicianGain;
    case JobCategory::kArcher:
    case JobCategory::kThief:
      return constants::kArcherThiefGain;
    case JobCategory::kPirate:
      return constants::kPirateGain;
    case JobCategory::kBeginner:
      break;
  }
  return constants::kBeginnerGain;
}

using constants::kSingleSpBook;
constexpr int32_t kFirstSpBook = 1;

struct BeginnerMainStatJob {
  job::Job job = job::Job::kNovice;
  constants::BeginnerMainStats stats;
};

constexpr std::array<BeginnerMainStatJob, 9> kBeginnerMainStatJobs = {{
    {.job = job::Job::kMercedesJr, .stats = constants::kDexMainStat},
    {.job = job::Job::kPhantomJr, .stats = constants::kLukMainStat},
    {.job = job::Job::kLuminousJr, .stats = constants::kIntMainStat},
    {.job = job::Job::kHiddenJr, .stats = constants::kStrMainStat},
    {.job = job::Job::kDSlayerJr, .stats = constants::kStrMainStat},
    {.job = job::Job::kResHybridJr, .stats = constants::kXenonMainStats},
    {.job = job::Job::kHayatoJr, .stats = constants::kStrMainStat},
    {.job = job::Job::kKannaJr, .stats = constants::kIntMainStat},
    {.job = job::Job::kABursterJr, .stats = constants::kDexMainStat},
}};

// The job level detail a job advancement reaches, 0 for a beginner
int32_t GetAdvancementStage(const int32_t job) {
  return job::IsBeginnerJob(job) ? 0 : job::GetJobLevelDetail(job);
}

// The band level falls in, the last one past every band
const constants::SpBand& FindSpBand(const constants::SpSchedule& schedule,
                                    const int32_t level) {
  for (const constants::SpBand& band : schedule.bands) {
    if (level <= band.last_level) {
      return band;
    }
  }
  return schedule.bands.back();
}

// get_default_provide_sp 0xE581A0
int32_t GetDefaultProvideSp(const int32_t level) {
  if (level < constants::kSteppedSpFirstLevel) {
    return constants::kLevelUpSp;
  }
  if (level > constants::kSteppedSpLastLevel) {
    return 0;
  }
  const int32_t sp =
      ((level - constants::kSteppedSpFirstLevel) / kLevelsPerDecade) +
      constants::kLevelUpSp;
  if (level % kLevelsPerDecade % constants::kDoubleSpLevelStep == 0) {
    return sp * constants::kDoubleSpMultiplier;
  }
  return sp;
}

int32_t GetBandLevelUpSp(const constants::SpSchedule& schedule,
                         const constants::SpBand& band, const int32_t level) {
  return schedule.stepped_sp ? GetDefaultProvideSp(level) : band.sp;
}

int32_t SumBandLevelUpSp(const constants::SpSchedule& schedule,
                         const constants::SpBand& band, const int32_t above,
                         const int32_t through) {
  int32_t sp = 0;
  for (int32_t level = above + 1; level <= through; ++level) {
    sp += GetBandLevelUpSp(schedule, band, level);
  }
  return sp;
}

void AddGrant(JobAdvanceGrants& result, const uint8_t book, const int32_t sp,
              const int16_t ap) {
  if (sp <= 0 && ap <= 0) {
    return;
  }
  for (JobAdvanceGrant& grant : std::span(result.grants).first(result.count)) {
    if (grant.book == book) {
      grant.sp += sp;
      grant.ap = static_cast<int16_t>(grant.ap + ap);
      return;
    }
  }
  if (result.count < result.grants.size()) {
    result.grants.at(result.count++) =
        JobAdvanceGrant{.book = book, .sp = sp, .ap = ap};
  }
}

}  // namespace

int64_t GetNextLevelExp(const int32_t level) {
  if (std::cmp_greater(level, kMaxLevel)) {
    return kNoNextLevelExp;
  }
  return kNextLevelExp[static_cast<size_t>(std::max(level, 1))];
}

int64_t GetDeathExpLoss(const int32_t level) {
  const int64_t next = GetNextLevelExp(level);
  if (std::cmp_greater_equal(level, kMaxLevel) || next <= 0) {
    return 0;
  }
  return next * constants::kDeathExpLossPercent / 100;
}

int64_t GetExpToLevel(const int32_t level, const int64_t exp,
                      const int32_t target) {
  const int32_t last = std::min<int32_t>(target, kMaxLevel);
  int64_t needed = 0;
  for (int32_t current = std::max(level, 1); current < last; ++current) {
    needed += GetNextLevelExp(current);
  }
  return std::max<int64_t>(needed - exp, 0);
}

bool IsNoManaJob(const int32_t job) {
  return std::ranges::any_of(kNoManaBranches,
                             [job](const job::Job branch) {
                               return job::IsJobBranch(job, branch);
                             }) ||
         std::ranges::contains(kNoManaJobs, job, job::JobId);
}

bool CanIncMhpOrMmp(const int32_t job, const int32_t level) {
  // CanIncMHPorMMP 0x12C9870: a Demon Avenger skips the level rule
  return job::IsDAvengerJob(job) || level >= kIncMhpMinLevel;
}

int32_t GetApMaxHpGain(const int32_t job) {
  return job::IsDAvengerJob(job) ? constants::kDAvengerApMaxHpGain
                                 : constants::kApMaxHpMpGain;
}

namespace {

// get_IncValArray 0xD012A0 level rows at 0x1B0A810 by get_job_category
constexpr std::array<int32_t, 10> kLevelUpMinHpByCategory = {12, 64, 10, 20, 20,
                                                             22, 37, 0,  0,  0};
// get_IncValArray 0xD012A0 job / 1000 == 2 rows for categories 1 to 4
constexpr std::array<int32_t, 4> kRace2LevelUpMinHp = {44, 16, 20, 20};

// The formula v3 * (level - from) + base of most get_minHP rows
int32_t MinHpLine(const int32_t per_level, const int32_t level,
                  const int32_t from, const int32_t base) {
  return per_level * (level - from) + base;
}

// get_minHP 0xD01500 for the cannon, demon, Mercedes and Xenon lines
int32_t GetHybridMinHp(const int32_t job, const int32_t level,
                       const int32_t per_level) {
  switch (job) {
    case 501:
    case 2310:
    case 2311:
    case 2312:
    case 2410:
    case 2411:
    case 2412:
    case 3610:
    case 3611:
    case 3612:
      return MinHpLine(per_level, level, 10, job == 501 ? 358 : 408);
    case 530:
    case 531:
    case 532:
      return MinHpLine(per_level, level, 10, 658);
    case 2002:
    case 2003:
    case 3002:
      return 158;
    case 2300:
    case 2400:
    case 3600:
      return MinHpLine(per_level, level, 10, 258);
    case 3001:
      return MinHpLine(per_level, level, 1, 50);
    case 3100:
    case 3101:
      return MinHpLine(per_level, level, 1, 250);
    case 3110:
    case 3111:
    case 3112:
    case 3120:
    case 3121:
    case 3122:
      return MinHpLine(per_level, level, 1, 550);
    default:
      return 0;
  }
}

// get_minHP 0xD01500 for Battle Mage, Wild Hunter, Mechanic and AB
int32_t GetResistanceMinHp(const int32_t job, const int32_t level,
                           const int32_t per_level) {
  switch (job) {
    case 3200:
    case 3300:
    case 3500:
    case 6500:
      return MinHpLine(per_level, level, 10, 308);
    case 3210:
    case 3211:
    case 3212:
      return MinHpLine(per_level, level, 10, 508);
    case 3310:
    case 3311:
    case 3312:
    case 3510:
    case 3511:
    case 3512:
    case 6510:
    case 6511:
    case 6512:
      return MinHpLine(per_level, level, 10, 458);
    default:
      return 0;
  }
}

// get_minHP 0xD01500 for Hayato and Kanna
int32_t GetSengokuMinHp(const int32_t job, const int32_t level,
                        const int32_t per_level) {
  switch (job) {
    case 4001:
    case 4002:
      return 158;
    case 4100:
      return MinHpLine(per_level, level, 10, 408);
    case 4110:
    case 4111:
    case 4112:
      return MinHpLine(per_level, level, 10, 758);
    case 4200:
      return MinHpLine(per_level, level, 10, 358);
    case 4210:
    case 4211:
    case 4212:
      return MinHpLine(per_level, level, 10, 658);
    default:
      return 0;
  }
}

// get_minHP 0xD01500 cygnus branch, Dawn Warrior 1st job adding 250
int32_t GetCygnusMinHp(const int32_t job, const int32_t level,
                       const int32_t per_level) {
  const bool beginner = job::IsBeginnerJob(job);
  const int32_t start = beginner ? MinHpLine(per_level, level, 1, 50) : 194;
  const int32_t gained = beginner ? 0 : per_level * (level - 10);
  const int32_t late =
      (job / 10 == 51 || job / 10 == 151) && level > 30 ? 30 * (level - 30) : 0;
  int32_t advancement = 0;
  const int32_t category = job::GetJobCategory(job);
  if (category == 5 || category == 3 || category == 1) {
    const int32_t job_level = job::GetJobLevel(job);
    if (job_level >= 1) {
      advancement = job::IsSoulMasterJob(job) ? 250 : 150;
    }
    if (job_level >= 2) {
      advancement += 300;
    }
  }
  return start + gained + advancement + late;
}

// get_minHP 0xD01500 LABEL_44: the explorer, Zero and Shade rows
int32_t GetExplorerMinHp(const int32_t job, const int32_t level,
                         const int32_t per_level) {
  const int32_t line = job / 10;
  if (line == 11 || job::IsZeroJob(job)) {
    return MinHpLine(per_level, level, 10, 658);
  }
  if (job == 100 || line == 12 || line == 13) {
    return MinHpLine(per_level, level, 10, 358);
  }
  if (job == 200 || line == 21 || line == 22 || line == 23) {
    return MinHpLine(per_level, level, 8, 134);
  }
  const bool cygnus = job / 1000 == 1;
  if (line == 31 || line == 32 || line == 41 || line == 42 || line == 52) {
    return MinHpLine(per_level, level, 10, cygnus ? 608 : 558);
  }
  if (line == 51 || job / 100 == 25 || job == 2005) {
    return MinHpLine(per_level, level, 10, 30 * level - (cygnus ? 592 : 642));
  }
  return 0;
}

}  // namespace

int32_t GetLevelUpMinHp(const int32_t job) {
  const int32_t category = job::GetJobCategory(job);
  if (category < 0 ||
      std::cmp_greater_equal(category, kLevelUpMinHpByCategory.size())) {
    return 0;
  }
  if (job / 10 == 53 || job == 501) {
    return 37;
  }
  if (job::IsLuminousJob(job)) {
    return 16;
  }
  if (job / 1000 == 2 && category >= 1 &&
      std::cmp_less_equal(category, kRace2LevelUpMinHp.size())) {
    return kRace2LevelUpMinHp[static_cast<size_t>(category - 1)];
  }
  const int32_t branch = job / 100;
  if (branch == 32) {
    return 34;
  }
  if (branch == 33) {
    return 20;
  }
  if (branch == 35) {
    return 22;
  }
  if (job::IsDSlayerJob(job)) {
    return 52;
  }
  if (job::IsAngelicBursterJob(job)) {
    return 28;
  }
  if (job::IsDAvengerJob(job)) {
    return 30;
  }
  if (job::IsXenonJob(job)) {
    return 20;
  }
  if (job::IsZeroJob(job)) {
    return 64;
  }
  if (job / 10 == 57 || job == 508) {
    return 44;
  }
  if (branch == 112 || job == 11000) {
    return 37;
  }
  if (branch == 41 || job == 4001) {
    return 44;
  }
  if (job::IsKannaJob(job)) {
    return 40;
  }
  return kLevelUpMinHpByCategory[static_cast<size_t>(category)];
}

int32_t GetMinHp(const int32_t job, const int32_t level) {
  const int32_t per_level = GetLevelUpMinHp(job);
  const int32_t branch = job / 100;
  if (branch == 22 && job != 2001) {
    return MinHpLine(per_level, level, 10, 158);
  }
  if (branch == 21 && job != 2000) {
    return MinHpLine(per_level, level, 10, 408);
  }
  if (job / 1000 == 4) {
    return GetSengokuMinHp(job, level, per_level);
  }
  if (branch == 32 || branch == 33 || branch == 35 ||
      job::IsAngelicBursterJob(job)) {
    return GetResistanceMinHp(job, level, per_level);
  }
  if (job / 10 == 53 || job == 501 || branch == 31 || job == 3001 ||
      job::IsMercedesJob(job) || job::IsXenonJob(job)) {
    return GetHybridMinHp(job, level, per_level);
  }
  if (job::IsLuminousJob(job)) {
    return MinHpLine(per_level, level, 10, 158);
  }
  if (job / 1000 == 1) {
    return GetCygnusMinHp(job, level, per_level);
  }
  const int32_t advancement = job % 1000;
  if (advancement >= 0 && advancement <= 2) {
    return 158;
  }
  if (advancement >= 430 && advancement <= 434) {
    return MinHpLine(per_level, level, 10, 1008);
  }
  if (advancement == 300 || advancement == 400 || advancement == 500) {
    return MinHpLine(per_level, level, 10, job / 1000 == 1 ? 308 : 258);
  }
  return GetExplorerMinHp(job, level, per_level);
}

namespace {

// get_IncValArray 0xD012A0 level rows at 0x1B0A810, the fourth dword
constexpr std::array<int32_t, 10> kLevelUpMinMpByCategory = {10, 4,  22, 14, 14,
                                                             18, 18, 0,  0,  0};
// get_IncValArray 0xD012A0 job / 1000 == 2 rows, the fourth dword
constexpr std::array<int32_t, 4> kRace2LevelUpMinMp = {4, 35, 14, 14};

// get_minMP 0xD01D00 for the cannon, Demon Slayer and Mercedes lines
int32_t GetHybridMinMp(const int32_t job, const int32_t level,
                       const int32_t per_level) {
  switch (job) {
    case 501:
      return MinHpLine(per_level, level, 10, 95);
    case 530:
    case 531:
    case 532:
      return MinHpLine(per_level, level, 10, 245);
    case 2002:
    case 2003:
      return 95;
    case 2300:
    case 2400:
      return MinHpLine(per_level, level, 10, 195);
    case 2310:
    case 2311:
    case 2312:
    case 2410:
    case 2411:
    case 2412:
      return MinHpLine(per_level, level, 10, 345);
    case 3001:
    case 3100:
    case 3110:
    case 3111:
    case 3112:
      return 10;
    default:
      return 0;
  }
}

// get_minMP 0xD01D00 for Battle Mage, Wild Hunter and Mechanic
int32_t GetResistanceMinMp(const int32_t job, const int32_t level,
                           const int32_t per_level) {
  switch (job) {
    case 3300:
    case 3500:
      return MinHpLine(per_level, level, 10, 145);
    case 3200:
    case 3310:
    case 3311:
    case 3312:
    case 3510:
    case 3511:
    case 3512:
      return MinHpLine(per_level, level, 10, 245);
    case 3210:
    case 3211:
    case 3212:
      return MinHpLine(per_level, level, 10, 345);
    default:
      return 0;
  }
}

// get_minMP 0xD01D00 for Hayato, Kanna and Luminous
int32_t GetSengokuLuminousMinMp(const int32_t job, const int32_t level,
                                const int32_t per_level) {
  switch (job) {
    case 4001:
    case 4002:
      return 95;
    case 4100:
      return MinHpLine(per_level, level, 10, 95);
    case 4110:
    case 4111:
    case 4112:
      return MinHpLine(per_level, level, 10, 195);
    case 4200:
      return MinHpLine(per_level, level, 10, 295);
    case 4210:
    case 4211:
    case 4212:
      return MinHpLine(per_level, level, 10, 595);
    case 2700:
      return MinHpLine(per_level, level, 10, 245);
    case 2710:
      return MinHpLine(per_level, level, 10, 545);
    case 2711:
    case 2712:
      return MinHpLine(per_level, level, 10, 845);
    default:
      return 0;
  }
}

// get_minMP 0xD01D00 cygnus branch, Soul Master adding nothing
int32_t GetCygnusMinMp(const int32_t job, const int32_t level,
                       const int32_t per_level) {
  const bool beginner = job::IsBeginnerJob(job);
  const int32_t start = beginner ? MinHpLine(per_level, level, 1, 50) : 113;
  const int32_t gained = beginner ? 0 : per_level * (level - 10);
  int32_t advancement = 0;
  const int32_t category = job::GetJobCategory(job);
  if ((category == 5 || category == 3 || category == 1) &&
      !job::IsSoulMasterJob(job)) {
    const int32_t job_level = job::GetJobLevel(job);
    if (job_level >= 1) {
      advancement = 50;
    }
    if (job_level >= 2) {
      advancement += 150;
    }
  }
  return start + advancement + gained;
}

// get_minMP 0xD01D00 LABEL_53: the explorer rows
int32_t GetExplorerMinMp(const int32_t job, const int32_t level,
                         const int32_t per_level) {
  const int32_t line = job / 10;
  if (line == 11 || job == 100) {
    return MinHpLine(per_level, level, 10, 95);
  }
  if (line == 12 || line == 13) {
    return MinHpLine(per_level, level, 10, 195);
  }
  if (line == 21 || line == 22 || line == 23) {
    return (level - 8) * (per_level + 20) + 625;
  }
  if (line == 31 || line == 32 || line == 41 || line == 42 || line == 52) {
    return MinHpLine(per_level, level, 10, 275);
  }
  return 0;
}

}  // namespace

int32_t GetLevelUpMinMp(const int32_t job) {
  const int32_t category = job::GetJobCategory(job);
  if (category < 0 ||
      std::cmp_greater_equal(category, kLevelUpMinMpByCategory.size())) {
    return 0;
  }
  if (job / 10 == 53 || job == 501) {
    return 18;
  }
  if (job::IsLuminousJob(job)) {
    return 198;
  }
  if (job / 1000 == 2 && category >= 1 &&
      std::cmp_less_equal(category, kRace2LevelUpMinMp.size())) {
    return kRace2LevelUpMinMp[static_cast<size_t>(category - 1)];
  }
  const int32_t branch = job / 100;
  if (branch == 32) {
    return 22;
  }
  if (branch == 33 || job::IsXenonJob(job)) {
    return 14;
  }
  if (branch == 35 || job / 10 == 57 || job == 508) {
    return 18;
  }
  if (job::IsDSlayerJob(job) || job::IsAngelicBursterJob(job) ||
      job::IsDAvengerJob(job) || job::IsZeroJob(job) || job::IsKannaJob(job)) {
    return 0;
  }
  if (branch == 112 || job == 11000) {
    return 22;
  }
  if (branch == 41 || job == 4001) {
    return 4;
  }
  return kLevelUpMinMpByCategory[static_cast<size_t>(category)];
}

int32_t GetMinMp(const int32_t job, const int32_t level) {
  const int32_t per_level = GetLevelUpMinMp(job);
  const int32_t branch = job / 100;
  if (branch == 22 && job != 2001) {
    if (job >= 2210 && job <= 2214) {
      return MinHpLine(per_level, level, 10, 100 * (job % 10) + 325);
    }
    return MinHpLine(per_level, level, 10, job >= 2215 ? 725 : 225);
  }
  if (branch == 21 && job != 2000) {
    if (job == 2100) {
      return MinHpLine(per_level, level, 10, 95);
    }
    return job >= 2110 && job <= 2112 ? MinHpLine(per_level, level, 10, 195)
                                      : 0;
  }
  if (job / 1000 == 4 || job::IsLuminousJob(job)) {
    return GetSengokuLuminousMinMp(job, level, per_level);
  }
  if (branch == 32 || branch == 33 || branch == 35) {
    return GetResistanceMinMp(job, level, per_level);
  }
  if (job / 10 == 53 || job == 501 || branch == 31 || job == 3001 ||
      job::IsMercedesJob(job)) {
    return GetHybridMinMp(job, level, per_level);
  }
  if (job / 1000 == 1) {
    return GetCygnusMinMp(job, level, per_level);
  }
  const int32_t advancement = job % 1000;
  if (advancement >= 430 && advancement <= 434) {
    return MinHpLine(per_level, level, 10, 495);
  }
  if (advancement == 200) {
    return (level - 8) * (per_level + 20) + 175;
  }
  if (advancement == 0 || advancement == 1) {
    return 95;
  }
  if (advancement == 300 || advancement == 400 || advancement == 500) {
    return MinHpLine(per_level, level, 10, 125);
  }
  return GetExplorerMinMp(job, level, per_level);
}

BeginnerApRule GetBeginnerApRule(const int32_t job, const int32_t level) {
  if (!job::IsBeginnerJob(job) || job::IsBeastTamerJob(job) ||
      level > kAutoApMaxLevel) {
    return BeginnerApRule::kNone;
  }
  // GetIdealStatUp 0xD217D0 assigns for job % 1000 == 0 and Evan's beginner
  if (job % kRaceModulo == 0 || job == job::JobId(job::Job::kEvanJr)) {
    return BeginnerApRule::kStrThenDex;
  }
  return BeginnerApRule::kLowestMainStat;
}

uint64_t GetBeginnerMainStats(const int32_t job) {
  const auto* const found = std::ranges::find(
      kBeginnerMainStatJobs, job,
      [](const BeginnerMainStatJob& entry) { return job::JobId(entry.job); });
  if (found == kBeginnerMainStatJobs.end()) {
    return 0;
  }
  const constants::BeginnerMainStats stats = found->stats;
  return (stats.str ? cs::kStr : 0) | (stats.dex ? cs::kDex : 0) |
         (stats.int_ ? cs::kInt : 0) | (stats.luk ? cs::kLuk : 0);
}

LevelUpGain GetLevelUpGain(const int32_t job) {
  const constants::LevelUpHpMp hp_mp = GetLevelUpHpMp(job);
  return LevelUpGain{
      .ap = constants::kLevelUpAp,
      .max_hp = hp_mp.max_hp,
      .max_mp = IsNoManaJob(job) ? 0 : hp_mp.max_mp,
  };
}

uint8_t GetSpBook(const int32_t job) {
  if (!job::IsExtendSpJob(job)) {
    return kSingleSpBook;
  }
  // CUISkill::Draw 0x121AB30 shows the SP of the book its tab index names
  const int32_t book =
      job::IsDualJob(job) ? job::GetJobLevelDetail(job) : job::GetJobLevel(job);
  return static_cast<uint8_t>(std::max(book, kFirstSpBook));
}

const constants::SpSchedule& GetSpSchedule(const int32_t job,
                                           const int32_t sub_job) {
  if (job::IsEvanJob(job)) {
    return constants::kEvanSpSchedule;
  }
  if (job::IsDualJob(job) || job::IsDualJobBorn(job, sub_job)) {
    return constants::kDualBladeSpSchedule;
  }
  if (job::IsZeroJob(job)) {
    return constants::kZeroSpSchedule;
  }
  if (job::IsBeastTamerJob(job)) {
    return constants::kBeastTamerSpSchedule;
  }
  if (!job::IsExtendSpJob(job)) {
    return constants::kSingleSpSchedule;
  }
  return constants::kStandardSpSchedule;
}

LevelUpSp GetLevelUpSp(const int32_t job, const int32_t sub_job,
                       const int32_t level) {
  if (job::IsBeginnerJob(job)) {
    return {};
  }
  const constants::SpSchedule& schedule = GetSpSchedule(job, sub_job);
  if (level <= schedule.first_level) {
    return {};
  }
  const constants::SpBand& band = FindSpBand(schedule, level);
  const int32_t sp = GetBandLevelUpSp(schedule, band, level);
  return LevelUpSp{
      .book = band.book, .sp = sp, .split_book = schedule.split_book};
}

int32_t GetSp(const CharacterStat& stat, const uint8_t book) {
  if (book == kSingleSpBook) {
    return stat.sp;
  }
  const ExtendSp& extend = stat.extend_sp;
  for (size_t i = 0; i < extend.count; ++i) {
    if (extend.sp_sets[i].job_level == book) {
      return extend.sp_sets[i].sp;
    }
  }
  return 0;
}

bool IncSp(CharacterStat& stat, const uint8_t book, const int32_t delta) {
  if (book == kSingleSpBook) {
    const int64_t sp = int64_t{stat.sp} + delta;
    if (sp < 0 || sp > std::numeric_limits<int16_t>::max()) {
      return false;
    }
    stat.sp = static_cast<int16_t>(sp);
    return true;
  }
  ExtendSp& extend = stat.extend_sp;
  for (size_t i = 0; i < extend.count; ++i) {
    SpSet& set = extend.sp_sets[i];
    if (set.job_level != book) {
      continue;
    }
    const int64_t sp = int64_t{set.sp} + delta;
    if (sp < 0 || sp > std::numeric_limits<int32_t>::max()) {
      return false;
    }
    set.sp = static_cast<int32_t>(sp);
    return true;
  }
  if (delta < 0 || extend.count >= extend.sp_sets.size()) {
    return delta == 0;
  }
  extend.sp_sets[extend.count] = SpSet{.job_level = book, .sp = delta};
  ++extend.count;
  return true;
}

JobAdvanceGrants GetJobAdvanceGrants(const int32_t old_job,
                                     const int32_t new_job,
                                     const int32_t sub_job,
                                     const int32_t level) {
  JobAdvanceGrants result;
  const int32_t to = GetAdvancementStage(new_job);
  if (to <= 0) {
    return result;
  }
  const constants::SpSchedule& schedule = GetSpSchedule(new_job, sub_job);
  const int32_t from = GetAdvancementStage(old_job);
  for (const constants::SpStage& stage : schedule.stages) {
    if (stage.job_level_detail > from && stage.job_level_detail <= to) {
      AddGrant(result, stage.book, stage.sp, stage.ap);
    }
  }
  if (!job::IsBeginnerJob(old_job)) {
    return result;
  }
  int32_t below = schedule.first_level;
  for (const constants::SpBand& band : schedule.bands) {
    const int32_t through = std::min(level, band.last_level);
    if (through > below) {
      AddGrant(result, band.book,
               SumBandLevelUpSp(schedule, band, below, through), 0);
    }
    below = std::max(below, band.last_level);
  }
  return result;
}

}  // namespace lonems::game::character
