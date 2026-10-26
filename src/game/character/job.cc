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

}  // namespace lonems::game::character
