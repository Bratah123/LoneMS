#include "game/character/job.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>

namespace lonems::game::character {

namespace {

bool IsJobIn(int32_t job, std::span<const int32_t> jobs) {
  return std::ranges::contains(jobs, job);
}

// is_adventurer_warrior 0x63DB20.
constexpr std::array<int32_t, 10> kAdventurerWarriorJobs = {
    100, 110, 111, 112, 120, 121, 122, 130, 131, 132};
// is_adventurer_mage 0x63DB70.
constexpr std::array<int32_t, 10> kAdventurerMageJobs = {
    200, 210, 211, 212, 220, 221, 222, 230, 231, 232};
// is_adventurer_archor 0x4A10F0.
constexpr std::array<int32_t, 7> kAdventurerArcherJobs = {300, 310, 311, 312,
                                                          320, 321, 322};
// is_adventurer_rogue 0x5B1550 (plus job / 10 == 43, the dual blade).
constexpr std::array<int32_t, 7> kAdventurerRogueJobs = {400, 410, 411, 412,
                                                         420, 421, 422};
// is_adventurer_pirate 0x63DBD0 (plus is_cannonshooter_job 0x63DAF0).
constexpr std::array<int32_t, 7> kAdventurerPirateJobs = {500, 510, 511, 512,
                                                          520, 521, 522};

bool IsAdventurerJob(int32_t job) {
  return IsJobIn(job, kAdventurerWarriorJobs) ||
         IsJobIn(job, kAdventurerMageJobs) ||
         IsJobIn(job, kAdventurerArcherJobs) ||
         IsJobIn(job, kAdventurerRogueJobs) || job / 10 == 43 ||
         IsJobIn(job, kAdventurerPirateJobs) || job / 10 == 53 || job == 501;
}

// sub_5B1EA0 (is_ignore_master_level_for_common by role): never mastered.
constexpr std::array<int32_t, 26> kIgnoreMasterLevelSkills = {
    1120012,  1320011,  2121009,  2221009,  2321010,  3210015,  4110012,
    4210012,  4340010,  4340012,  5120011,  5120012,  5220012,  5220014,
    5320007,  5321004,  5321006,  21120011, 21120014, 22181004, 23120011,
    23120013, 23121008, 33120010, 35120014, 51120000};
// sub_5B1FA0: dual blade and Mihile skills that always use a master level.
constexpr std::array<int32_t, 14> kAlwaysMasterLevelSkills = {
    4311003,   4321006,   4330009,   4331002,   4341004,
    4341007,   101000101, 101100101, 101100201, 101110102,
    101110200, 101110203, 101120104, 101120204};
// is_skill_need_master_level 0x5B2010: Evan skills read only at job level
// 9 or 10, plus these three.
constexpr std::array<int32_t, 3> kEvanMasterLevelSkills = {22111001, 22140000,
                                                           22141002};
constexpr int32_t kEvanNoMasterLevelSkill = 22171004;
constexpr int32_t kNoMasterLevelSkill = 42120024;
constexpr int32_t kSkillJobDivisor = 10000;
constexpr int32_t kSkillCategoryDivisor = 1000000;
// is_making_skill_recipe 0x5B1E10 / 92xx0000: making skills.
constexpr int32_t kMakingSkillCategory = 92;
// sub_4A1160: skill job 8000 / 8001.
constexpr int32_t kNoMasterLevelJob1 = 8000;
constexpr int32_t kNoMasterLevelJob2 = 8001;
// sub_5B1610: skill job 9500.
constexpr int32_t kNoMasterLevelJob3 = 9500;
// sub_471740 (is_beginner_job by role).
constexpr std::array<int32_t, 13> kBeginnerJobs = {2001, 2002, 2003, 2004, 2005,
                                                   3001, 3002, 4001, 4002, 5000,
                                                   6000, 6001, 8001};
constexpr int32_t kFourthJobLevel = 4;
constexpr int32_t kEvanMasterJobLevelLow = 9;
constexpr int32_t kEvanMasterJobLevelHigh = 10;
constexpr int32_t kEvanMaxJobLevel = 10;
constexpr int32_t kFirstJobLevel = 2;
constexpr int32_t kAdventurerMaxJobLevel = 4;

bool IsMakingSkillRecipe(int32_t skill_id) {
  if (skill_id / kSkillCategoryDivisor == kMakingSkillCategory &&
      skill_id % kSkillJobDivisor == 0) {
    return false;
  }
  const int32_t book = kSkillJobDivisor * (skill_id / kSkillJobDivisor);
  return book / kSkillCategoryDivisor == kMakingSkillCategory &&
         book % kSkillJobDivisor == 0;
}

}  // namespace

// is_extendsp_job 0x63DC20: the predicates it chains, in the same order.
bool IsExtendSpJob(int32_t job) {
  return job == 0 || IsAdventurerJob(job) || job / 10 == 57 || job == 508 ||
         job / 1000 == 4 || job / 1000 == 1 || job / 1000 == 3 ||
         job / 100 == 22 || job == 2001 || IsMercedesJob(job) ||
         job / 100 == 24 || job == 2003 || job / 1000 == 5 || job / 100 == 27 ||
         job == 2004 || job / 1000 == 6 || IsZeroJob(job) || job / 100 == 25 ||
         job == 2005 || job / 100 == 21 || job == 2000;
}

// is_zero_job 0x4A10C0.
bool IsZeroJob(int32_t job) {
  return job == 10000 || job == 10100 || job == 10110 || job == 10111 ||
         job == 10112;
}

bool IsDemonJob(int32_t job) { return job / 100 == 31 || job == 3001; }

bool IsXenonJob(int32_t job) { return job / 100 == 36 || job == 3002; }

// sub_4A84D0, called by AvatarLook_Decode for the ear and tail block.
bool IsBeastTamerJob(int32_t job) { return job / 100 == 112 || job == 11000; }

// is_mercedes_job 0x5B1490.
bool IsMercedesJob(int32_t job) { return job / 100 == 23 || job == 2002; }

// GW_CharacterStat::Decode 0x6C50D0 reads nDefFaceAcc only for these.
bool HasDefFaceAcc(int32_t job) {
  return IsDemonJob(job) || IsXenonJob(job) || IsBeastTamerJob(job);
}

// sub_471740 (is_beginner_job by role).
bool IsBeginnerJob(int32_t job) {
  return job % 1000 == 0 || IsJobIn(job, kBeginnerJobs);
}

// is_evan_job 0x4717E0.
bool IsEvanJob(int32_t job) { return job / 100 == 22 || job == 2001; }

// is_dual_job: job / 10 == 43.
bool IsDualJob(int32_t job) { return job / 10 == 43; }

// sub_4718E0 (get_job_level by role): 1 for beginners, else 2 + grade.
int32_t GetJobLevel(int32_t job) {
  if (IsBeginnerJob(job) || job % 100 == 0 || job == 501 || job == 3101 ||
      job == 508) {
    return 1;
  }
  const int32_t level =
      (IsDualJob(job) ? job % 10 / 2 : job % 10) + kFirstJobLevel;
  if (level >= kFirstJobLevel &&
      (level <= kAdventurerMaxJobLevel ||
       (level <= kEvanMaxJobLevel && IsEvanJob(job)))) {
    return level;
  }
  return 0;
}

// is_skill_need_master_level 0x5B2010; CharacterData::Decode reads the
// master level of a skill only when this is true.
bool IsSkillNeedMasterLevel(int32_t skill_id) {
  const int32_t job = skill_id / kSkillJobDivisor;
  if (std::ranges::contains(kIgnoreMasterLevelSkills, skill_id) ||
      (skill_id / kSkillCategoryDivisor == kMakingSkillCategory &&
       skill_id % kSkillJobDivisor == 0) ||
      IsMakingSkillRecipe(skill_id) || job == kNoMasterLevelJob1 ||
      job == kNoMasterLevelJob2) {
    return false;
  }
  if (IsBeginnerJob(job) || (skill_id > 0 && job == kNoMasterLevelJob3) ||
      skill_id == kNoMasterLevelSkill || IsBeastTamerJob(job)) {
    return false;
  }
  const int32_t job_level = GetJobLevel(job);
  if (IsEvanJob(job)) {
    return skill_id != kEvanNoMasterLevelSkill &&
           (job_level == kEvanMasterJobLevelLow ||
            job_level == kEvanMasterJobLevelHigh ||
            std::ranges::contains(kEvanMasterLevelSkills, skill_id));
  }
  return std::ranges::contains(kAlwaysMasterLevelSkills, skill_id) ||
         (job_level == kFourthJobLevel && !IsZeroJob(job));
}

}  // namespace lonems::game::character
