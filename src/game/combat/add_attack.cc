#include "game/combat/add_attack.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

namespace {

// The SkillValues of the chain's first skill: the hit allowed next, and until
constexpr size_t kAddAttackSkillValue = 0;
constexpr size_t kAddAttackDeadlineValue = 1;

[[nodiscard]] int64_t SteadyMillis(
    const std::chrono::steady_clock::time_point now) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             now.time_since_epoch())
      .count();
}

}  // namespace

void OpenAddAttack(user::User& user, const int32_t chain_skill_id,
                   const int32_t skill_id,
                   const std::chrono::milliseconds window) {
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
  if (entry == nullptr ||
      entry->add_attack_type() != kAddAttackTypeMeleeNoConsume ||
      entry->add_attack_skill() <= 0) {
    return;
  }
  std::ignore = user.SetSkillValue(chain_skill_id, kAddAttackSkillValue,
                                   entry->add_attack_skill());
  std::ignore = user.SetSkillValue(chain_skill_id, kAddAttackDeadlineValue,
                                   util::NowSteadyMillis() + window.count());
}

AttackGate TakeAddAttack(user::User& user, const int32_t chain_skill_id,
                         const int32_t skill_id,
                         const std::chrono::steady_clock::time_point now) {
  const int64_t allowed =
      user.skill_values().Get(chain_skill_id, kAddAttackSkillValue);
  const int64_t deadline =
      user.skill_values().Get(chain_skill_id, kAddAttackDeadlineValue);
  user.ClearSkillValues(chain_skill_id);
  if (allowed != skill_id) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "follow-up hit not after the one before"};
  }
  if (SteadyMillis(now) > deadline) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "follow-up hit after its window"};
  }
  return AttackGate{.result = AttackGateResult::kAllowFree, .reason = {}};
}

}  // namespace lonems::game::combat
