#include "game/skill/cygnus/cygnus.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <tuple>

#include "game/character/character_data.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill_id.h"
#include "user/combat/user_skills.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// job / 100 % 10 of a Cygnus Knight: 1 Dawn Warrior to 5 Thunder Breaker
constexpr int32_t kCygnusClassDivisor = 100;
constexpr int32_t kCygnusClassModulo = 10;

// Each class's Elemental Harmony, by its lv2 stat, from Dawn Warrior on
constexpr std::array kElementalHarmonySkills = {
    SkillId::kNoblesseElementalHarmony246,
    SkillId::kNoblesseElementalHarmony248,
    SkillId::kNoblesseElementalHarmony247,
    SkillId::kNoblesseElementalHarmony249,
    SkillId::kNoblesseElementalHarmony246,
};

void TeachMissingSkill(user::User& user, const SkillId id) {
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(SkillIdValue(id));
  if (entry == nullptr || entry->max_level() <= 0 ||
      user.character_data().GetSkillRecord(SkillIdValue(id)) != nullptr) {
    return;
  }
  std::ignore = user.skills().TeachSkill(SkillIdValue(id), entry->max_level(),
                                         std::nullopt);
}

}  // namespace

bool IsCygnusKnightJob(const int32_t job) {
  return job::IsJobRace(job, job::JobRace::kCygnus) &&
         job != job::JobId(job::Job::kNoblesse);
}

void GrantNoblesseClassSkills(user::User& user) {
  const int32_t job = user.character_data().character_stat().job;
  if (!IsCygnusKnightJob(job)) {
    return;
  }
  const int32_t index = (job / kCygnusClassDivisor % kCygnusClassModulo) - 1;
  if (index < 0 ||
      static_cast<size_t>(index) >= kElementalHarmonySkills.size()) {
    return;
  }
  TeachMissingSkill(user, kElementalHarmonySkills[static_cast<size_t>(index)]);
  TeachMissingSkill(user, SkillId::kNoblesseElementalExpert);
}

void ApplyGloryOfTheGuardians(user::User& user, const wz::SkillEntry& skill,
                              const int32_t level) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_JOB_EVENT(JobScope::Race(job::JobRace::kCygnus), JobEvent::kJobChanged) {
  GrantNoblesseClassSkills(user);
}

LONEMS_JOB_EVENT(JobScope::Race(job::JobRace::kCygnus), JobEvent::kEnterField) {
  GrantNoblesseClassSkills(user);
}

}  // namespace lonems::game::skill
