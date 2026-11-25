#include "game/job/job_event.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/job/job.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::game::job {

namespace {

struct JobEventEntry {
  JobScope scope;
  JobEventHook hook;
};

constexpr size_t kJobEventCount = std::to_underlying(JobEvent::kCount);
// Events no server code runs yet: a hook on one would never be called
constexpr auto kJobEventsWithoutCaller =
    std::to_array<JobEvent>({JobEvent::kCharacterCreated});

std::array<std::vector<JobEventEntry>, kJobEventCount>& JobEventHooks() {
  static std::array<std::vector<JobEventEntry>, kJobEventCount> hooks;
  return hooks;
}

struct JobSkillGateEntry {
  JobScope scope;
  JobSkillGateHook hook;
};

std::vector<JobSkillGateEntry>& JobSkillGates() {
  static std::vector<JobSkillGateEntry> gates;
  return gates;
}

bool FreezeJobSkillGates() {
  std::vector<JobSkillGateEntry>& gates = JobSkillGates();
  std::ranges::stable_sort(gates, {}, [](const JobSkillGateEntry& entry) {
    return entry.scope.kind();
  });
  bool valid = true;
  for (size_t i = 0; i < gates.size(); ++i) {
    for (size_t j = 0; j < i; ++j) {
      if (gates[j].scope == gates[i].scope) {
        util::LogError("[Job] two skill gates with one scope");
        valid = false;
      }
    }
  }
  gates.shrink_to_fit();
  return valid;
}

}  // namespace

std::string_view JobEventName(const JobEvent event) {
  switch (event) {
    case JobEvent::kCharacterCreated:
      return "kCharacterCreated";
    case JobEvent::kLevelUp:
      return "kLevelUp";
    case JobEvent::kJobChanged:
      return "kJobChanged";
    case JobEvent::kEnterField:
      return "kEnterField";
    case JobEvent::kDeath:
      return "kDeath";
    case JobEvent::kExpGained:
      return "kExpGained";
    case JobEvent::kAbilityUp:
      return "kAbilityUp";
    case JobEvent::kCount:
      break;
  }
  return "unknown";
}

bool JobScope::Matches(const int32_t job) const {
  switch (kind_) {
    case Kind::kRace:
      return job::IsJobRace(job, static_cast<job::JobRace>(job_));
    case Kind::kBranch:
      return job::IsJobBranch(job, static_cast<job::Job>(job_));
    case Kind::kLine:
      return job::IsJobLine(job, static_cast<job::Job>(job_));
    case Kind::kExact:
      return job == job_;
    case Kind::kPredicate:
      return predicate_ != nullptr && predicate_(job);
  }
  return false;
}

void RegisterJobEvent(const JobScope scope, const JobEvent event,
                      const JobEventHook hook) {
  if (event >= JobEvent::kCount) {
    return;
  }
  JobEventHooks()[std::to_underlying(event)].push_back(
      {.scope = scope, .hook = hook});
}

bool FreezeJobEvents() {
  bool valid = true;
  size_t total = 0;
  for (size_t index = 0; index < kJobEventCount; ++index) {
    const auto event = static_cast<JobEvent>(index);
    std::vector<JobEventEntry>& hooks = JobEventHooks()[index];
    if (!hooks.empty() &&
        std::ranges::contains(kJobEventsWithoutCaller, event)) {
      util::LogError("[Job] {} has {} hooks but nothing runs it yet",
                     JobEventName(event), hooks.size());
      valid = false;
    }
    std::ranges::stable_sort(hooks, {}, [](const JobEventEntry& entry) {
      return entry.scope.kind();
    });
    for (size_t i = 0; i < hooks.size(); ++i) {
      for (size_t j = 0; j < i; ++j) {
        if (hooks[j].scope == hooks[i].scope) {
          util::LogError("[Job] {} has two hooks with one scope",
                         JobEventName(event));
          valid = false;
        }
      }
    }
    hooks.shrink_to_fit();
    total += hooks.size();
  }
  if (!FreezeJobSkillGates()) {
    valid = false;
  }
  util::LogInfo("[Job] {} job event hooks and {} skill gates registered", total,
                JobSkillGates().size());
  return valid;
}

void RunJobEvent(user::User& user, const JobEvent event,
                 const JobEventData& data) {
  if (event >= JobEvent::kCount) {
    return;
  }
  const int32_t job = user.character_data().character_stat().job;
  for (const JobEventEntry& entry :
       JobEventHooks()[std::to_underlying(event)]) {
    if (entry.scope.Matches(job)) {
      entry.hook(user, data);
    }
  }
}

void RegisterJobSkillGate(const JobScope scope, const JobSkillGateHook hook) {
  JobSkillGates().push_back({.scope = scope, .hook = hook});
}

std::optional<std::string_view> CheckJobSkillGates(const user::User& user,
                                                   const int32_t skill_id) {
  const int32_t job = user.character_data().character_stat().job;
  for (const JobSkillGateEntry& entry : JobSkillGates()) {
    if (!entry.scope.Matches(job)) {
      continue;
    }
    if (const std::optional<std::string_view> refused =
            entry.hook(user, skill_id)) {
      return refused;
    }
  }
  return std::nullopt;
}

}  // namespace lonems::game::job
