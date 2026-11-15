#ifndef LONEMS_GAME_SKILL_HEROES_SHADE_SHADE_H_
#define LONEMS_GAME_SKILL_HEROES_SHADE_SHADE_H_

#include <chrono>
#include <cstdint>

#include "game/combat/attack_handler.h"
#include "game/job/job.h"
#include "game/skill/skill_id.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// is_hidden_skill 0xC6D590: the branch 25 jobs and the beginner 2005
[[nodiscard]] constexpr bool IsShadeJob(const int32_t job) {
  return job::IsJobBranch(job, job::Job::kHidden1) ||
         job == job::JobId(job::Job::kHiddenJr);
}

// The fox atoms, which no Shade on-attack proc fires from
[[nodiscard]] constexpr bool IsShadeFoxAtomSkill(const int32_t skill_id) {
  return skill_id == SkillIdValue(SkillId::kHidden2FoxSpirits10) ||
         skill_id == SkillIdValue(SkillId::kHidden4FireFoxSpirits115);
}

// The SkillValues key of the one addAttack ticket CAddAttackAfterSkill keeps
inline constexpr int32_t kShadeChainKey =
    SkillIdValue(SkillId::kHidden1SwiftStrike);
// How long after an accepted chain hit its type 1 follow-up is accepted
inline constexpr std::chrono::milliseconds kShadeChainWindow{3000};

// Opens the ticket for the hit's addAttack follow-up, if it has one
void OpenShadeChain(user::User& user, int32_t skill_id);
// The follow-up the ticket allows, free once. Refused without the ticket
[[nodiscard]] combat::AttackGate TakeShadeChain(
    user::User& user, int32_t skill_id,
    std::chrono::steady_clock::time_point now);

// SpiritGuard n is the charges Spirit Ward 25121209 has left
[[nodiscard]] bool HoldsSpiritWard(const user::User& user);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_HEROES_SHADE_SHADE_H_
