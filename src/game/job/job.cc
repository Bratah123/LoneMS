#include "game/job/job.h"

#include <algorithm>
#include <array>
#include <cstdint>

#include "game/skill/skill_id.h"

namespace lonems::game::job {

namespace {

using skill::SkillId;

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
// is_common_skill 0x4A1160: skill job 8000 / 8001
constexpr int32_t kNoMasterLevelJob1 = 8000;
constexpr int32_t kNoMasterLevelJob2 = 8001;
// is_field_attack_obj_skill 0x5B1610: skill job 9500
constexpr int32_t kNoMasterLevelJob3 = 9500;
constexpr int32_t kFourthJobLevel = 4;
constexpr int32_t kEvanMasterJobLevelLow = 9;
constexpr int32_t kEvanMasterJobLevelHigh = 10;

}  // namespace

// is_skill_need_master_level 0x5B2010. Decode reads a master level if true
bool IsSkillNeedMasterLevel(const int32_t skill_id) {
  const int32_t job = skill_id / detail::kSkillJobDivisor;
  const auto id = static_cast<SkillId>(skill_id);
  if (std::ranges::contains(kIgnoreMasterLevelSkills, id) ||
      IsMakingSkill(skill_id) || IsMakingSkillRecipe(skill_id) ||
      job == kNoMasterLevelJob1 || job == kNoMasterLevelJob2) {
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
