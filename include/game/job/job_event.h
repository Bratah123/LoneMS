#ifndef LONEMS_GAME_JOB_JOB_EVENT_H_
#define LONEMS_GAME_JOB_JOB_EVENT_H_

#include <cstdint>
#include <string_view>

#include "game/character/job.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::job {

// FreezeJobEvents refuses hooks on kCharacterCreated (no caller)
enum class JobEvent : uint8_t {
  kCharacterCreated,
  kLevelUp,
  kJobChanged,
  kEnterField,
  kDeath,
  kCount,
};

[[nodiscard]] std::string_view JobEventName(JobEvent event);

struct LevelUpEvent {
  int32_t old_level = 0;
  int32_t new_level = 0;
};

struct JobChangedEvent {
  int32_t old_job = 0;
  int32_t new_job = 0;
};

// Only the member of the event that fired is set
struct JobEventData {
  LevelUpEvent level_up;
  JobChangedEvent job_changed;
};

using JobPredicate = bool (*)(int32_t job);

// The jobs a hook runs for. Run order: race, branch, line, exact, predicate
class JobScope {
 public:
  enum class Kind : uint8_t { kRace, kBranch, kLine, kExact, kPredicate };

  [[nodiscard]] static constexpr JobScope Race(const character::JobRace race) {
    return {Kind::kRace, static_cast<int32_t>(race), nullptr};
  }
  [[nodiscard]] static constexpr JobScope Branch(const character::Job job) {
    return {Kind::kBranch, character::JobId(job), nullptr};
  }
  [[nodiscard]] static constexpr JobScope Line(const character::Job job) {
    return {Kind::kLine, character::JobId(job), nullptr};
  }
  [[nodiscard]] static constexpr JobScope Exact(const character::Job job) {
    return {Kind::kExact, character::JobId(job), nullptr};
  }
  [[nodiscard]] static constexpr JobScope Predicate(
      const JobPredicate predicate) {
    return {Kind::kPredicate, 0, predicate};
  }

  [[nodiscard]] bool Matches(int32_t job) const;
  [[nodiscard]] Kind kind() const { return kind_; }
  [[nodiscard]] bool operator==(const JobScope&) const = default;

 private:
  constexpr JobScope(const Kind kind, const int32_t job,
                     const JobPredicate predicate)
      : kind_(kind), job_(job), predicate_(predicate) {}

  Kind kind_;
  int32_t job_;
  JobPredicate predicate_;
};

using JobEventHook = void (*)(user::User& user, const JobEventData& event);

// Static init only, before FreezeJobEvents
void RegisterJobEvent(JobScope scope, JobEvent event, JobEventHook hook);
// Sorts hooks broad to narrow. False on a duplicate scope or an unrun event
[[nodiscard]] bool FreezeJobEvents();
// Runs every hook matching the job the user has when the event fires
void RunJobEvent(user::User& user, JobEvent event, const JobEventData& data);

}  // namespace lonems::game::job

#define LONEMS_JOB_EVENT_CONCAT_INNER(a, b) a##b
#define LONEMS_JOB_EVENT_CONCAT(a, b) LONEMS_JOB_EVENT_CONCAT_INNER(a, b)
#define LONEMS_JOB_EVENT_IMPL(scope, job_event, counter)                      \
  static void LONEMS_JOB_EVENT_CONCAT(LoneMSJobEvent, counter)(               \
      ::lonems::user::User & user,                                            \
      const ::lonems::game::job::JobEventData& event);                        \
  [[maybe_unused]] static const bool LONEMS_JOB_EVENT_CONCAT(                 \
      kLoneMSJobEventRegistered, counter) = [] {                              \
    using ::lonems::game::job::JobEvent;                                      \
    using ::lonems::game::job::JobScope;                                      \
    ::lonems::game::job::RegisterJobEvent(                                    \
        scope, job_event, &LONEMS_JOB_EVENT_CONCAT(LoneMSJobEvent, counter)); \
    return true;                                                              \
  }();                                                                        \
  static void LONEMS_JOB_EVENT_CONCAT(LoneMSJobEvent, counter)(               \
      [[maybe_unused]] ::lonems::user::User & user,                           \
      [[maybe_unused]] const ::lonems::game::job::JobEventData& event)
#define LONEMS_JOB_EVENT(scope, job_event) \
  LONEMS_JOB_EVENT_IMPL(scope, job_event, __COUNTER__)

#endif  // LONEMS_GAME_JOB_JOB_EVENT_H_
