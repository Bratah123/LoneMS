#include "game/job/job_event.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "game/character/job.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::game::job {

namespace {

struct JobEventEntry {
  JobScope scope;
  JobEventHook hook;
};

constexpr size_t kJobEventCount = static_cast<size_t>(JobEvent::kCount);
// Events no server code runs yet: a hook on one would never be called
constexpr auto kJobEventsWithoutCaller =
    std::to_array<JobEvent>({JobEvent::kCharacterCreated});

std::array<std::vector<JobEventEntry>, kJobEventCount>& JobEventHooks() {
  static std::array<std::vector<JobEventEntry>, kJobEventCount> hooks;
  return hooks;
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
    case JobEvent::kCount:
      break;
  }
  return "unknown";
}

bool JobScope::Matches(const int32_t job) const {
  switch (kind_) {
    case Kind::kRace:
      return character::IsJobRace(job, static_cast<character::JobRace>(job_));
    case Kind::kBranch:
      return character::IsJobBranch(job, static_cast<character::Job>(job_));
    case Kind::kLine:
      return character::IsJobLine(job, static_cast<character::Job>(job_));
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
  JobEventHooks()[static_cast<size_t>(event)].push_back(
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
  util::LogInfo("[Job] {} job event hooks registered", total);
  return valid;
}

void RunJobEvent(user::User& user, const JobEvent event,
                 const JobEventData& data) {
  if (event >= JobEvent::kCount) {
    return;
  }
  const int32_t job = user.character_data().character_stat().job;
  for (const JobEventEntry& entry :
       JobEventHooks()[static_cast<size_t>(event)]) {
    if (entry.scope.Matches(job)) {
      entry.hook(user, data);
    }
  }
}

}  // namespace lonems::game::job
