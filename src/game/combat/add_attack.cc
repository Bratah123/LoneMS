#include "game/combat/add_attack.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/job/job.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

namespace {

// The SkillValues of the chain's first skill: the hit allowed next, and until
constexpr size_t kAddAttackSkillValue = 0;
constexpr size_t kAddAttackDeadlineValue = 1;

// A chain key holds either the pair above or this parent and deadline
constexpr size_t kFollowUpParentValue = 0;
constexpr size_t kFollowUpDeadlineValue = 1;
constexpr int64_t kNoFollowUpParent = 0;

struct AddAttackSwap {
  skill::SkillId follow_up;
  std::array<int32_t, 2> sent;
};
// 0x15577D7: a picked 5710025 goes out as 5710026 (Up) or 5710024 (Down)
constexpr auto kAddAttackSwaps = std::to_array<AddAttackSwap>({
    {.follow_up = skill::SkillId::kUnknownJett3Skill25,
     .sent = {skill::SkillIdValue(skill::SkillId::kUnknownJett3Skill26),
              skill::SkillIdValue(skill::SkillId::kUnknownJett3Skill24)}},
});

[[nodiscard]] bool IsListedFollowUp(const wz::SkillEntry& parent,
                                    const int32_t skill_id) {
  return std::ranges::any_of(
      parent.add_attack_skills(), [skill_id](const int32_t follow_up) {
        return follow_up == skill_id ||
               std::ranges::contains(AddAttackSwaps(follow_up), skill_id);
      });
}

// is_hidden_skill 0xC6D590: a root of job branch 25, or the beginner 2005
constexpr int32_t kHiddenJobBranch = 25;
constexpr int32_t kJobBranchDivisor = 100;
// A second CP 458 this soon after a restart leaves the cooltime as it is
constexpr auto kRestartedCooltimeSlack = std::chrono::seconds(1);
// Chains loop back to their parent, so this bounds the walk over the steps
constexpr int32_t kMaxResetChainSteps = 4;

struct PaidGrenade {
  int32_t skill_id = 0;
  PaidGrenadeFunction take = nullptr;
};

std::vector<PaidGrenade>& PaidGrenades() {
  static std::vector<PaidGrenade> grenades;
  return grenades;
}

[[nodiscard]] bool IsHiddenSkill(const int32_t skill_id) {
  const int32_t root = skill::GetSkillRoot(skill_id);
  return root / kJobBranchDivisor == kHiddenJobBranch ||
         root == std::to_underlying(job::Job::kHiddenJr);
}

// ResetAddSkill 0x4A6CF0 tests the held step's isAuto (+14), not the parent's
[[nodiscard]] bool HasPressedStep(const wz::SkillEntry& parent) {
  const wz::SkillEntry* step = &parent;
  for (int32_t depth = 0; step != nullptr && step->add_attack_skill() > 0 &&
                          depth < kMaxResetChainSteps;
       ++depth) {
    if (!step->add_attack_is_auto()) {
      return true;
    }
    step = wz::SkillInfo::Get().GetSkill(step->add_attack_skill());
  }
  return false;
}

}  // namespace

void NoteAddAttackLink(user::User& user, const int32_t chain_skill_id,
                       const wz::SkillEntry* skill,
                       const std::chrono::steady_clock::time_point now) {
  user.ClearSkillValues(chain_skill_id);
  if (skill == nullptr || skill->add_attack_type() != 0 ||
      std::ranges::none_of(skill->add_attack_skills(),
                           [&user](const int32_t follow_up) {
                             return user.GetLearnedSkill(follow_up).learned();
                           })) {
    return;
  }
  std::ignore = user.SetSkillValue(chain_skill_id, kFollowUpParentValue,
                                   skill->skill_id());
  std::ignore =
      user.SetSkillValue(chain_skill_id, kFollowUpDeadlineValue,
                         util::SteadyMillis(now + kAddAttackLinkWindow));
}

bool TakeAddAttackLink(user::User& user, const int32_t chain_skill_id,
                       const int32_t skill_id,
                       const std::chrono::steady_clock::time_point now) {
  const auto parent_id = static_cast<int32_t>(
      user.skill_values().Get(chain_skill_id, kFollowUpParentValue));
  const int64_t deadline =
      user.skill_values().Get(chain_skill_id, kFollowUpDeadlineValue);
  user.ClearSkillValues(chain_skill_id);
  const wz::SkillEntry* parent = wz::SkillInfo::Get().GetSkill(parent_id);
  return parent != nullptr && util::SteadyMillis(now) <= deadline &&
         IsListedFollowUp(*parent, skill_id);
}

void OpenAddAttack(user::User& user, const int32_t chain_skill_id,
                   const int32_t skill_id,
                   const std::chrono::milliseconds window) {
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
  if (entry == nullptr ||
      entry->add_attack_type() != kAddAttackTypeMeleeNoConsume ||
      entry->add_attack_skill() <= 0) {
    return;
  }
  OpenFollowUpAttack(user, chain_skill_id, entry->add_attack_skill(), window);
}

void OpenFollowUpAttack(user::User& user, const int32_t chain_skill_id,
                        const int32_t follow_up_skill_id,
                        const std::chrono::milliseconds window) {
  std::ignore = user.SetSkillValue(chain_skill_id, kAddAttackSkillValue,
                                   follow_up_skill_id);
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
  if (util::SteadyMillis(now) > deadline) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "follow-up hit after its window"};
  }
  return AttackGate{.result = AttackGateResult::kAllowFree, .reason = {}};
}

std::span<const int32_t> AddAttackSwaps(const int32_t follow_up) {
  const auto* found =
      std::ranges::find(kAddAttackSwaps, static_cast<skill::SkillId>(follow_up),
                        &AddAttackSwap::follow_up);
  if (found == kAddAttackSwaps.end()) {
    return {};
  }
  return found->sent;
}

void OpenAddAttackFollowUps(user::User& user, const int32_t chain_skill_id,
                            const int32_t parent_skill_id,
                            const std::chrono::milliseconds window) {
  const wz::SkillEntry* parent = wz::SkillInfo::Get().GetSkill(parent_skill_id);
  if (parent == nullptr ||
      parent->add_attack_type() < kAddAttackTypeMeleeNoConsume ||
      parent->add_attack_type() > kAddAttackTypeMagicNoConsume ||
      std::ranges::none_of(parent->add_attack_skills(),
                           [&user](const int32_t follow_up) {
                             return user.GetLearnedSkill(follow_up).learned();
                           })) {
    return;
  }
  std::ignore =
      user.SetSkillValue(chain_skill_id, kFollowUpParentValue, parent_skill_id);
  std::ignore = user.SetSkillValue(chain_skill_id, kFollowUpDeadlineValue,
                                   util::NowSteadyMillis() + window.count());
}

bool TakeAddAttackFollowUp(user::User& user, const int32_t chain_skill_id,
                           const int32_t skill_id,
                           const std::chrono::steady_clock::time_point now) {
  const skill::SkillValues& values = user.skill_values();
  const int64_t parent_skill_id =
      values.Get(chain_skill_id, kFollowUpParentValue);
  if (parent_skill_id == kNoFollowUpParent ||
      util::SteadyMillis(now) >
          values.Get(chain_skill_id, kFollowUpDeadlineValue)) {
    return false;
  }
  const wz::SkillEntry* parent =
      wz::SkillInfo::Get().GetSkill(static_cast<int32_t>(parent_skill_id));
  if (parent == nullptr || !IsListedFollowUp(*parent, skill_id)) {
    return false;
  }
  std::ignore = user.SetSkillValue(chain_skill_id, kFollowUpParentValue,
                                   kNoFollowUpParent);
  return true;
}

void RegisterPaidGrenade(const int32_t skill_id,
                         const PaidGrenadeFunction take) {
  PaidGrenades().push_back({.skill_id = skill_id, .take = take});
}

std::optional<AttackReach> TakePaidGrenade(
    user::User& user, const int32_t skill_id,
    const std::chrono::steady_clock::time_point now) {
  const std::vector<PaidGrenade>& grenades = PaidGrenades();
  const auto found =
      std::ranges::find(grenades, skill_id, &PaidGrenade::skill_id);
  if (found == grenades.end()) {
    return std::nullopt;
  }
  return found->take(user, skill_id, now);
}

void ResetAddAttack(user::User& user, const int32_t skill_id,
                    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogWarn("[User] {} CP 458 for skill {} refused: {}",
                  user.character_id(), skill_id, why);
  };
  if (!IsZeroSkill(skill_id) && !IsHiddenSkill(skill_id)) {
    refuse("not a Zero or hidden skill");
    return;
  }
  const stat::LearnedSkill parent = user.GetLearnedSkill(skill_id);
  if (!parent.learned() || !HasPressedStep(*parent.entry)) {
    refuse("not a learned skill with a pressed follow-up");
    return;
  }
  if (std::ranges::none_of(parent.entry->add_attack_skills(),
                           [&user](const int32_t follow_up) {
                             return user.GetLearnedSkill(follow_up).learned();
                           })) {
    refuse("its follow-up is not learned, so no chain opened");
    return;
  }
  const int32_t seconds = parent.data().cooltime();
  if (seconds <= 0 || !user.IsSkillCoolingDown(skill_id, now)) {
    return;
  }
  const auto full = std::chrono::seconds(seconds);
  if (user.SkillCooltimeLeft(skill_id, now) > full - kRestartedCooltimeSlack) {
    return;
  }
  user.SetSkillCooltime(skill_id, seconds, now);
}

}  // namespace lonems::game::combat
