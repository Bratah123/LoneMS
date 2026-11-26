#include "game/combat/calc_damage/damage_branch.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "game/stat/temporary_stat.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

namespace {

struct PendingHook {
  DamageBranchStep step = DamageBranchStep::kPCriticalPassive;
  uint32_t address = 0;
  // 0 for a hook that runs for every used skill
  int32_t skill_id = 0;
  std::optional<job::JobScope> job_scope;
  std::optional<stat::CharacterTemporaryStat> required_cts;
  DamageBranchHookFunction function = nullptr;
  size_t order = 0;
};

std::vector<PendingHook>& PendingHooks() {
  static std::vector<PendingHook> hooks;
  return hooks;
}

struct UnportedBranch {
  uint32_t address = 0;
  // 0 for a branch any used skill may take
  int32_t skill_id = 0;
  DamageBranchUnportedFunction function = nullptr;
};

// Sorted by skill id once FreezeDamageBranchHooks ran
std::vector<UnportedBranch>& UnportedBranches() {
  static std::vector<UnportedBranch> branches;
  return branches;
}

bool FreezeUnportedBranches() {
  std::vector<UnportedBranch>& branches = UnportedBranches();
  bool valid = true;
  for (const UnportedBranch& branch : branches) {
    const bool in_function = (branch.address >= kPDamageForPvMBegin &&
                              branch.address < kPDamageForPvMEnd) ||
                             (branch.address >= kMDamageForPvMBegin &&
                              branch.address < kMDamageForPvMEnd);
    if (branch.function == nullptr || !in_function) {
      util::LogError("[Damage] the unported branch at {:#x} is invalid",
                     branch.address);
      valid = false;
    }
    if (branch.skill_id != 0 &&
        wz::SkillInfo::Get().GetSkill(branch.skill_id) == nullptr) {
      util::LogError(
          "[Damage] the unported branch at {:#x} names skill {}, which "
          "Skill.wz lacks",
          branch.address, branch.skill_id);
      valid = false;
    }
  }
  std::ranges::stable_sort(branches, {}, &UnportedBranch::skill_id);
  branches.shrink_to_fit();
  return valid;
}

bool IsInStepFunction(const DamageBranchStep step, const uint32_t address) {
  if (IsPDamageStep(step)) {
    return address >= kPDamageForPvMBegin && address < kPDamageForPvMEnd;
  }
  return address >= kMDamageForPvMBegin && address < kMDamageForPvMEnd;
}

bool RunsBefore(const PendingHook* first, const PendingHook* second) {
  if (first->step != second->step) {
    return first->step < second->step;
  }
  if (first->address != second->address) {
    return first->address < second->address;
  }
  return first->order < second->order;
}

bool CheckHooks(std::span<const PendingHook> pending) {
  bool valid = true;
  for (const PendingHook& hook : pending) {
    if (hook.function == nullptr) {
      util::LogError("[Damage] a {} hook at {:#x} has no function",
                     DamageBranchStepName(hook.step), hook.address);
      valid = false;
    }
    if (!IsInStepFunction(hook.step, hook.address)) {
      util::LogError("[Damage] the {} hook at {:#x} is outside its function",
                     DamageBranchStepName(hook.step), hook.address);
      valid = false;
    }
    if (hook.skill_id != 0 &&
        wz::SkillInfo::Get().GetSkill(hook.skill_id) == nullptr) {
      util::LogError(
          "[Damage] the {} hook at {:#x} names skill {}, which "
          "Skill.wz lacks",
          DamageBranchStepName(hook.step), hook.address, hook.skill_id);
      valid = false;
    }
  }
  std::vector<const PendingHook*> sorted;
  sorted.reserve(pending.size());
  for (const PendingHook& hook : pending) {
    sorted.push_back(&hook);
  }
  std::ranges::sort(sorted, [](const PendingHook* a, const PendingHook* b) {
    return std::tie(a->step, a->address, a->skill_id) <
           std::tie(b->step, b->address, b->skill_id);
  });
  for (size_t i = 1; i < sorted.size(); ++i) {
    const PendingHook& previous = *sorted[i - 1];
    const PendingHook& hook = *sorted[i];
    if (previous.step != hook.step || previous.address != hook.address) {
      continue;
    }
    if (previous.skill_id == hook.skill_id || previous.skill_id == 0) {
      util::LogError("[Damage] two {} hooks at {:#x} overlap (skill {})",
                     DamageBranchStepName(hook.step), hook.address,
                     hook.skill_id);
      valid = false;
    }
  }
  return valid;
}

}  // namespace

class DamageBranchTable {
 public:
  static DamageBranchTable& Get() {
    static DamageBranchTable table;
    return table;
  }

  bool Freeze() {
    const std::span<const PendingHook> pending = PendingHooks();
    const bool valid = CheckHooks(pending);
    hooks_.clear();
    skill_ids_.clear();
    sets_.clear();
    std::vector<const PendingHook*> generic;
    for (const PendingHook& hook : pending) {
      if (hook.skill_id == 0) {
        generic.push_back(&hook);
      } else {
        skill_ids_.push_back(hook.skill_id);
      }
    }
    std::ranges::sort(skill_ids_);
    const auto [first, last] = std::ranges::unique(skill_ids_);
    skill_ids_.erase(first, last);

    std::vector<std::pair<size_t, DamageBranchSet>> built;
    built.reserve(skill_ids_.size() + 1);
    built.push_back(Build(generic));
    for (const int32_t skill_id : skill_ids_) {
      std::vector<const PendingHook*> hooks = generic;
      for (const PendingHook& hook : pending) {
        if (hook.skill_id == skill_id) {
          hooks.push_back(&hook);
        }
      }
      built.push_back(Build(hooks));
    }
    hooks_.shrink_to_fit();
    skill_ids_.shrink_to_fit();
    sets_.reserve(skill_ids_.size());
    for (size_t i = 0; i < built.size(); ++i) {
      DamageBranchSet& set = built[i].second;
      set.hooks_ = std::span<const DamageBranchHook>(hooks_).subspan(
          built[i].first, set.begin_.back());
      if (i == 0) {
        default_set_ = set;
      } else {
        sets_.push_back(set);
      }
    }
    frozen_ = true;
    util::LogInfo("[Damage] {} damage branch hooks registered, {} keyed skills",
                  pending.size(), skill_ids_.size());
    return valid;
  }

  [[nodiscard]] const DamageBranchSet& Find(const int32_t skill_id) const {
    static const DamageBranchSet kEmpty;
    if (!frozen_) {
      return kEmpty;
    }
    const auto found = std::ranges::lower_bound(skill_ids_, skill_id);
    if (found == skill_ids_.end() || *found != skill_id) {
      return default_set_;
    }
    return sets_[static_cast<size_t>(found - skill_ids_.begin())];
  }

 private:
  std::pair<size_t, DamageBranchSet> Build(
      std::vector<const PendingHook*>& hooks) {
    std::ranges::sort(hooks, RunsBefore);
    const size_t first = hooks_.size();
    DamageBranchSet set;
    size_t next = 0;
    for (size_t step = 0; step < kDamageBranchStepCount; ++step) {
      set.begin_[step] = static_cast<uint32_t>(next);
      while (next < hooks.size() &&
             std::to_underlying(hooks[next]->step) == step) {
        hooks_.push_back({.function = hooks[next]->function,
                          .address = hooks[next]->address,
                          .job_scope = hooks[next]->job_scope,
                          .required_cts = hooks[next]->required_cts});
        ++next;
      }
    }
    set.begin_[kDamageBranchStepCount] = static_cast<uint32_t>(next);
    return {first, set};
  }

  std::vector<DamageBranchHook> hooks_;
  std::vector<int32_t> skill_ids_;
  std::vector<DamageBranchSet> sets_;
  DamageBranchSet default_set_;
  bool frozen_ = false;
};

void RegisterDamageBranchHook(
    const DamageBranchStep step, const uint32_t address,
    const std::initializer_list<skill::SkillId> skills,
    const std::optional<job::JobScope> job_scope,
    const DamageBranchHookFunction function,
    const std::optional<stat::CharacterTemporaryStat> required_cts) {
  std::vector<PendingHook>& pending = PendingHooks();
  if (skills.size() == 0) {
    pending.push_back({.step = step,
                       .address = address,
                       .job_scope = job_scope,
                       .required_cts = required_cts,
                       .function = function,
                       .order = pending.size()});
    return;
  }
  for (const skill::SkillId id : skills) {
    pending.push_back({.step = step,
                       .address = address,
                       .skill_id = skill::SkillIdValue(id),
                       .job_scope = job_scope,
                       .required_cts = required_cts,
                       .function = function,
                       .order = pending.size()});
  }
}

bool FreezeDamageBranchHooks() {
  const bool hooks_valid = DamageBranchTable::Get().Freeze();
  const bool unported_valid = FreezeUnportedBranches();
  return hooks_valid && unported_valid;
}

void RegisterUnportedDamageBranch(
    const uint32_t address, const std::initializer_list<skill::SkillId> skills,
    const DamageBranchUnportedFunction function) {
  std::vector<UnportedBranch>& branches = UnportedBranches();
  if (skills.size() == 0) {
    branches.push_back({.address = address, .function = function});
    return;
  }
  for (const skill::SkillId id : skills) {
    branches.push_back({.address = address,
                        .skill_id = skill::SkillIdValue(id),
                        .function = function});
  }
}

bool TakesUnportedDamageBranch(const CalcDamageUser& user,
                               const CalcDamageSkill& skill,
                               const CalcDamageMob& mob,
                               const CalcDamageAttack& attack) {
  const std::vector<UnportedBranch>& branches = UnportedBranches();
  const auto takes = [&](const UnportedBranch& branch) {
    return branch.function(user, skill, mob, attack);
  };
  const auto any =
      std::ranges::equal_range(branches, 0, {}, &UnportedBranch::skill_id);
  if (std::ranges::any_of(any, takes)) {
    return true;
  }
  if (skill.skill_id == 0) {
    return false;
  }
  const auto keyed = std::ranges::equal_range(branches, skill.skill_id, {},
                                              &UnportedBranch::skill_id);
  return std::ranges::any_of(keyed, takes);
}

const DamageBranchSet& FindDamageBranchSet(const int32_t skill_id) {
  return DamageBranchTable::Get().Find(skill_id);
}

ActiveDamageBranches::ActiveDamageBranches(
    const DamageBranchSet& set, const int32_t job,
    const stat::TemporaryStats* const temporary) {
  uint8_t count = 0;
  for (size_t step_index = 0; step_index < kDamageBranchStepCount;
       ++step_index) {
    begin_[step_index] = count;
    const auto step = static_cast<DamageBranchStep>(step_index);
    for (const DamageBranchHook& hook : set.hooks(step)) {
      if (hook.job_scope.has_value() && !hook.job_scope->Matches(job)) {
        continue;
      }
      if (hook.required_cts.has_value() &&
          (temporary == nullptr || !temporary->IsSet(*hook.required_cts))) {
        continue;
      }
      if (count < kMaxActiveHooks) {
        functions_[count] = hook.function;
        addresses_[count] = hook.address;
        ++count;
      }
    }
  }
  begin_[kDamageBranchStepCount] = count;
}

ActiveDamageBranchSlice ActiveDamageBranches::Slice(
    const DamageBranchStep step, const uint32_t first_address,
    const uint32_t last_address) const {
  const size_t step_index = std::to_underlying(step);
  uint8_t first = begin_[step_index];
  const uint8_t limit = begin_[step_index + 1];
  while (first < limit && addresses_[first] < first_address) {
    ++first;
  }
  uint8_t last = first;
  while (last < limit && addresses_[last] < last_address) {
    ++last;
  }
  return {.begin = first, .end = last};
}

void RunDamageBranchHooks(const std::span<const DamageBranchHook> hooks,
                          DamageBranchContext& context) {
  for (const DamageBranchHook& hook : hooks) {
    if (hook.job_scope.has_value() &&
        !hook.job_scope->Matches(context.user.job)) {
      continue;
    }
    if (hook.required_cts.has_value() &&
        (context.user.temporary_stats == nullptr ||
         !context.user.temporary_stats->IsSet(*hook.required_cts))) {
      continue;
    }
    hook.function(context);
    if (context.line_done) {
      return;
    }
  }
}

void RunDamageBranchHooks(const std::span<const DamageBranchHook> hooks,
                          const uint32_t first_address,
                          const uint32_t last_address,
                          DamageBranchContext& context) {
  for (const DamageBranchHook& hook : hooks) {
    if (hook.address >= last_address) {
      return;
    }
    if (hook.address < first_address) {
      continue;
    }
    if (hook.job_scope.has_value() &&
        !hook.job_scope->Matches(context.user.job)) {
      continue;
    }
    if (hook.required_cts.has_value() &&
        (context.user.temporary_stats == nullptr ||
         !context.user.temporary_stats->IsSet(*hook.required_cts))) {
      continue;
    }
    hook.function(context);
    if (context.line_done) {
      return;
    }
  }
}

LearnedSkill DamageBranchContext::Skill(const skill::SkillId id) const {
  if (user.skills == nullptr) {
    return {};
  }
  return user.skills->GetSkill(skill::SkillIdValue(id));
}

wz::SkillLevelData DamageBranchContext::LevelData(const wz::SkillEntry* entry,
                                                  const int32_t level) {
  if (entry == nullptr) {
    return {};
  }
  const wz::SkillLevelData data = entry->GetLevelData(level);
  return data.valid() ? data : entry->GetLevelData(1);
}

wz::SkillLevelData DamageBranchContext::SkillData(
    const skill::SkillId id) const {
  const LearnedSkill learned = Skill(id);
  const wz::SkillEntry* entry =
      learned.entry != nullptr
          ? learned.entry
          : wz::SkillInfo::Get().GetSkill(skill::SkillIdValue(id));
  return LevelData(entry, learned.level);
}

wz::SkillLevelData DamageBranchContext::SkillDataAt(const skill::SkillId id,
                                                    const int32_t level) {
  return LevelData(wz::SkillInfo::Get().GetSkill(skill::SkillIdValue(id)),
                   level);
}

int32_t DamageBranchContext::DamageOver(const wz::SkillEntry* entry,
                                        const wz::SkillLevelData& data) {
  return entry != nullptr && entry->Has(wz::SkillField::kMDamageOver)
             ? data.m_damage_over()
             : kDefaultDamageOver;
}

int32_t DamageBranchContext::TemporaryValue(
    const stat::CharacterTemporaryStat stat) const {
  return user.temporary_stats != nullptr ? user.temporary_stats->GetValue(stat)
                                         : 0;
}

int32_t DamageBranchContext::TemporaryReason(
    const stat::CharacterTemporaryStat stat) const {
  return user.temporary_stats != nullptr ? user.temporary_stats->GetReason(stat)
                                         : 0;
}

int32_t DamageBranchContext::MobMaxHpDamage() const {
  return util::TruncateToInt32(GetStarForceDamageRate(attack.star_force_class) *
                               static_cast<double>(mob.max_hp));
}

bool DamageBranchContext::UsedSkillIsAny(
    const std::initializer_list<skill::SkillId> ids) const {
  return std::ranges::any_of(ids, [this](const skill::SkillId id) {
    return skill.skill_id == skill::SkillIdValue(id);
  });
}

std::string_view DamageBranchStepName(const DamageBranchStep step) {
  switch (step) {
    case DamageBranchStep::kPCriticalPassive:
      return "PCriticalPassive";
    case DamageBranchStep::kPCriticalSetup:
      return "PCriticalSetup";
    case DamageBranchStep::kPLineCount:
      return "PLineCount";
    case DamageBranchStep::kPBeforeLines:
      return "PBeforeLines";
    case DamageBranchStep::kPLineBegin:
      return "PLineBegin";
    case DamageBranchStep::kPBeforeDarkness:
      return "PBeforeDarkness";
    case DamageBranchStep::kPAfterDarkness:
      return "PAfterDarkness";
    case DamageBranchStep::kPAfterHit:
      return "PAfterHit";
    case DamageBranchStep::kPAfterFixDamage:
      return "PAfterFixDamage";
    case DamageBranchStep::kPBaseDamage:
      return "PBaseDamage";
    case DamageBranchStep::kPElement:
      return "PElement";
    case DamageBranchStep::kPBeforeDefense:
      return "PBeforeDefense";
    case DamageBranchStep::kPSkillDamage:
      return "PSkillDamage";
    case DamageBranchStep::kPSkillDamageChain:
      return "PSkillDamageChain";
    case DamageBranchStep::kPSkillDamageBonus:
      return "PSkillDamageBonus";
    case DamageBranchStep::kPBeforeCritical:
      return "PBeforeCritical";
    case DamageBranchStep::kPAfterCritical:
      return "PAfterCritical";
    case DamageBranchStep::kPKeyDown:
      return "PKeyDown";
    case DamageBranchStep::kPAfterReincarnation:
      return "PAfterReincarnation";
    case DamageBranchStep::kPBeforeInstantDeath:
      return "PBeforeInstantDeath";
    case DamageBranchStep::kPDamageRate:
      return "PDamageRate";
    case DamageBranchStep::kPDamageRateBonus:
      return "PDamageRateBonus";
    case DamageBranchStep::kPAfterDamageRate:
      return "PAfterDamageRate";
    case DamageBranchStep::kPCap:
      return "PCap";
    case DamageBranchStep::kPShadowPartner:
      return "PShadowPartner";
    case DamageBranchStep::kPAfterPierrot:
      return "PAfterPierrot";
    case DamageBranchStep::kPAfterSoul:
      return "PAfterSoul";
    case DamageBranchStep::kPLineEnd:
      return "PLineEnd";
    case DamageBranchStep::kPFinish:
      return "PFinish";
    case DamageBranchStep::kMSetup:
      return "MSetup";
    case DamageBranchStep::kMCriticalSetup:
      return "MCriticalSetup";
    case DamageBranchStep::kMBeforeIceBlock:
      return "MBeforeIceBlock";
    case DamageBranchStep::kMAfterIceBlock:
      return "MAfterIceBlock";
    case DamageBranchStep::kMLineBegin:
      return "MLineBegin";
    case DamageBranchStep::kMSkillDamage:
      return "MSkillDamage";
    case DamageBranchStep::kMAfterCritical:
      return "MAfterCritical";
    case DamageBranchStep::kMDamageRate:
      return "MDamageRate";
    case DamageBranchStep::kMAfterDamageRate:
      return "MAfterDamageRate";
    case DamageBranchStep::kMLineEnd:
      return "MLineEnd";
    case DamageBranchStep::kMFinish:
      return "MFinish";
    case DamageBranchStep::kCount:
      break;
  }
  return "Unknown";
}

}  // namespace lonems::game::combat
