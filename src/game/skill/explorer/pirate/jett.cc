#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/job/jett_constants.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/combat/user_skills.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// The deadline of the CP 105 a paid Vortex Jump teleport allows
constexpr size_t kVortexJumpAttackDeadlineValue = 0;
constexpr int64_t kNoVortexJumpAttack = 0;

// HandleCtrlKeyDown 0x1506C56 casts these before Starline One while learned
constexpr auto kJettTutorialSkills = std::to_array<SkillId>({
    SkillId::kJettTutorialSkill1010,
    SkillId::kJettTutorialSkill1011,
    SkillId::kJettTutorialSkill1012,
});

[[nodiscard]] bool IsNotJettBeginnerJob(const int32_t job) {
  return job != job::JobId(job::Job::kJett);
}

}  // namespace

// TryRegisterTeleport 0x14D0C40 pays here, then blinks and sends its CP 105
LONEMS_SKILL_HANDLER(SkillId::kJettVortexJump) {
  std::ignore = user.skills().SetSkillValue(
      skill.skill_id(), kVortexJumpAttackDeadlineValue,
      util::NowSteadyMillis() + constants::kVortexJumpAttackWindow.count());
  SkillEventData teleported;
  teleported.teleported = {.skill_id = skill.skill_id(),
                           .from_x = user.position().x,
                           .from_y = user.position().y};
  RunSkillEvents(user, SkillEvent::kTeleported, teleported);
}

LONEMS_ATTACK_GATE(SkillId::kJettVortexJump) {
  const int64_t deadline = user.skills().skill_values().Get(
      request.skill_id, kVortexJumpAttackDeadlineValue);
  if (deadline == kNoVortexJumpAttack || util::SteadyMillis(now) > deadline) {
    return combat::AttackGate{};
  }
  std::ignore = user.skills().SetSkillValue(
      request.skill_id, kVortexJumpAttackDeadlineValue, kNoVortexJumpAttack);
  return combat::AttackGate{.result = combat::AttackGateResult::kAllowFree,
                            .reason = {}};
}

// is_data_based_velocity_jump_skill 0xC6C510, a jump with no stat
LONEMS_SKILL_HANDLER(SkillId::kJettTutorialSkill1011) {}

LONEMS_SKILL_HANDLER(SkillId::kJettGalacticMight) {
  ApplyWeaponBooster(user, skill, level);
}

// The Hectare tutorial's skills outlive no change of job
LONEMS_JOB_EVENT(JobScope::Predicate(&IsNotJettBeginnerJob),
                 JobEvent::kJobChanged) {
  size_t removed = 0;
  for (const SkillId id : kJettTutorialSkills) {
    if (user.skills().RemoveSkill(SkillIdValue(id))) {
      ++removed;
    }
  }
  if (removed > 0) {
    util::LogInfo(
        "[Skill] {} left the Jett beginner job, {} tutorial skills "
        "removed",
        user.character_id(), removed);
  }
}

}  // namespace lonems::game::skill
