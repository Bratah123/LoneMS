#ifndef LONEMS_GAME_FIELD_FIELD_INSTANCE_H_
#define LONEMS_GAME_FIELD_FIELD_INSTANCE_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "game/field/encounter/encounter.h"
#include "game/field/field_state.h"
#include "game/field/object_slots.h"
#include "util/rng.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::boss {
struct BossEntryGroup;
}

namespace lonems::game::field {

using FieldClock = std::chrono::steady_clock;

class Field;
struct FieldChannel;
class FieldInstance;
class FieldManager;

enum class FieldInstanceState : uint8_t {
  kOpen,
  // Every user inside is warped out, then the fields are destroyed
  kClosing,
  kClosed,
};

enum class FieldInstanceEndReason : uint8_t {
  kFinished,
  kTimeLimit,
  kMaxLifetime,
  kEmpty,
  kScriptError,
  kCommand,
  kShutdown,
};
[[nodiscard]] std::string_view FieldInstanceEndReasonName(
    FieldInstanceEndReason reason);

struct InstanceUserEntered {
  uint32_t character_id = 0;
  int32_t field_id = 0;
};

struct InstanceUserLeft {
  uint32_t character_id = 0;
  int32_t field_id = 0;
};

// A mob killed in one of the instance's fields, by id: never a Mob*
struct InstanceMobDied {
  ObjectId mob_id = 0;
  int32_t template_id = 0;
  int32_t field_id = 0;
  uint32_t killer = 0;
  int16_t x = 0;
  int16_t y = 0;
};

struct InstanceTimerFired {
  std::string name;
};

// The encounter applied its End action
struct InstanceEncounterEnded {
  EncounterResult result = EncounterResult::kCleared;
};

// Queued by the instance's fields and handed to the owner in the field tick
using FieldInstanceEvent =
    std::variant<InstanceUserEntered, InstanceUserLeft, InstanceMobDied,
                 InstanceTimerFired, InstanceEncounterEnded>;

enum class EncounterStartResult : uint8_t {
  kStarted,
  kAlreadyStarted,
  // No encounter is registered for the instance's entry field
  kNoEncounter,
  kNotOpen,
};

// Server-only. The logic an instance runs: an event script or C++ code
class FieldInstanceOwner {
 public:
  FieldInstanceOwner() = default;
  virtual ~FieldInstanceOwner() = default;
  FieldInstanceOwner(const FieldInstanceOwner&) = delete;
  FieldInstanceOwner& operator=(const FieldInstanceOwner&) = delete;
  FieldInstanceOwner(FieldInstanceOwner&&) = delete;
  FieldInstanceOwner& operator=(FieldInstanceOwner&&) = delete;

  // Before the first member enters
  virtual void OnStart(FieldInstance& instance) = 0;
  // The user stands in one of the instance's fields when this runs
  virtual void OnEnter(FieldInstance& instance, user::User& user,
                       int32_t field_id) = 0;
  virtual void OnLeave(FieldInstance& instance, uint32_t character_id,
                       int32_t field_id) = 0;
  virtual void OnMobDie(FieldInstance& instance,
                        const InstanceMobDied& mob) = 0;
  virtual void OnTimer(FieldInstance& instance, std::string_view name) = 0;
  // Once per started encounter: its End, or kFailed when the instance closes
  virtual void OnEncounterEnd(FieldInstance& instance, EncounterResult result);
  // Once, while the users are still inside
  virtual void OnEnd(FieldInstance& instance,
                     FieldInstanceEndReason reason) = 0;
};

struct FieldInstanceConfig {
  // Every field the instance holds, the first is where members enter
  std::vector<int32_t> field_ids;
  // Where members go when it ends. Unset: the entry field's forcedReturn
  std::optional<int32_t> return_field;
  uint8_t return_portal = 0;
  std::optional<std::chrono::seconds> time_limit;
  bool show_clock = false;
  // Logs only: the event script name, or the command that made it
  std::string name;
  const boss::BossEntryGroup* boss_entry = nullptr;
};

// A warp a hook asked for, run by the manager after the hook returns
struct InstanceWarp {
  // Zero warps every user inside the instance
  uint32_t character_id = 0;
  int32_t field_id = 0;
  std::optional<uint8_t> portal;
  // Into the instance's copy of the field, when the instance holds it
  bool inside = true;
  bool living_only = false;
};

// Server-only. A private copy of one or more fields, owned by a FieldManager.
// It owns its fields, timers and owner, so they all go when it is destroyed
class FieldInstance {
 public:
  FieldInstance(InstanceId id, FieldInstanceConfig config, int32_t return_field,
                std::unique_ptr<FieldInstanceOwner> owner,
                FieldManager& manager, const FieldChannel& channel,
                FieldClock::time_point now);
  ~FieldInstance();
  FieldInstance(const FieldInstance&) = delete;
  FieldInstance& operator=(const FieldInstance&) = delete;
  FieldInstance(FieldInstance&&) = delete;
  FieldInstance& operator=(FieldInstance&&) = delete;

  [[nodiscard]] InstanceId id() const { return id_; }
  [[nodiscard]] std::string_view name() const { return config_.name; }
  [[nodiscard]] FieldInstanceState state() const;
  [[nodiscard]] bool open() const { return !ending_.has_value(); }
  [[nodiscard]] std::span<const int32_t> field_ids() const {
    return config_.field_ids;
  }
  [[nodiscard]] int32_t entry_field_id() const {
    return config_.field_ids.front();
  }
  [[nodiscard]] bool Contains(int32_t field_id) const;
  // The shared field every exit leads to, checked to exist at creation
  [[nodiscard]] TransferTarget ExitTarget() const;
  [[nodiscard]] int32_t return_field() const { return return_field_; }
  [[nodiscard]] uint8_t return_portal() const { return config_.return_portal; }
  [[nodiscard]] const boss::BossEntryGroup* boss_entry() const {
    return config_.boss_entry;
  }
  [[nodiscard]] FieldInstanceOwner* owner() const { return owner_.get(); }
  [[nodiscard]] FieldManager& manager() const { return *manager_; }
  [[nodiscard]] FieldClock::time_point created() const { return created_; }
  [[nodiscard]] std::optional<FieldClock::time_point> deadline() const {
    return deadline_;
  }
  // The deadline when the time limit shows as every field's countdown
  [[nodiscard]] std::optional<FieldClock::time_point> clock_end() const {
    return config_.show_clock ? deadline_ : std::nullopt;
  }
  // The users in the instance's field pools
  [[nodiscard]] size_t user_count() const;

  [[nodiscard]] std::span<const uint32_t> members() const { return members_; }
  [[nodiscard]] bool IsMember(uint32_t character_id) const;
  // False when the instance is full or not open
  bool AddMember(uint32_t character_id);
  void RemoveMember(uint32_t character_id);
  // A member standing in one of the instance's fields, else null
  [[nodiscard]] user::User* FindUser(uint32_t character_id) const;
  // Every user inside, in field then pool order
  [[nodiscard]] std::vector<user::User*> users() const;
  // The live copy of one of its fields, created on first use. Null once the
  // instance is not open or for a field it does not hold
  [[nodiscard]] Field* GetField(int32_t field_id, FieldClock::time_point now);
  // The copy if it was created, else null
  [[nodiscard]] Field* FindField(int32_t field_id) const;
  [[nodiscard]] std::span<const std::unique_ptr<Field>> fields() const {
    return fields_;
  }

  // Called by Field::AddUser / RemoveUser for the instance's own fields
  void OnUserEntered(const user::User& user, int32_t field_id);
  void OnUserLeft(const user::User& user, int32_t field_id,
                  FieldClock::time_point now);
  void OnMobDied(const InstanceMobDied& mob);

  // Replaces a timer of the same name. False when the timer list is full
  bool SetTimer(std::string_view name, std::chrono::milliseconds delay,
                FieldClock::time_point now);
  bool CancelTimer(std::string_view name);
  // A shorter time limit counts from now. Never past the maximum lifetime
  void SetTimeLimit(std::chrono::seconds limit, FieldClock::time_point now);
  void QueueWarp(const InstanceWarp& warp);
  // The first call wins, later ones change nothing
  void Finish(FieldInstanceEndReason reason);

  // Builds the encounter registered for the entry field and runs OnStart
  EncounterStartResult StartEncounter(FieldClock::time_point now);
  // A script's signal to the running encounter. False when none runs
  bool SignalEncounter(int32_t field_id, int32_t signal, int64_t value,
                       FieldClock::time_point now);
  [[nodiscard]] Encounter* encounter() const { return encounter_.get(); }
  // The encounter while it runs (started, not ended, instance open)
  [[nodiscard]] Encounter* running_encounter() const;
  // The channel's generator, null when the channel has none
  [[nodiscard]] util::Rng* rng() const;
  // False when the queue is full or no encounter runs
  bool QueueEncounterAction(const EncounterActionBody& action);
  // Applies the queued encounter actions unless a drain already runs
  size_t DrainEncounterActions(FieldClock::time_point now);
  // Field 0 is the entry field. Only fields already built, never a new one
  [[nodiscard]] Field* FindEncounterField(int32_t field_id) const;

  // The manager's tick: its fields, timers, deadlines, owner events, warps
  // and closing
  void Update(FieldClock::time_point now);
  [[nodiscard]] bool closed() const {
    return ending_ && ending_->step == CloseStep::kClosed;
  }

 private:
  struct Timer {
    std::string name;
    FieldClock::time_point due;
  };

  enum class CloseStep : uint8_t {
    // The encounter and owner end hooks run at the next tick
    kEndHooks,
    // Every user inside is warped out each tick until the fields are empty
    kWarpOut,
    kClosed,
  };

  struct Ending {
    FieldInstanceEndReason reason;
    CloseStep step = CloseStep::kEndHooks;
  };

  void CheckDeadlines(FieldClock::time_point now);
  void FireTimers(FieldClock::time_point now);
  void DrainEvents(FieldClock::time_point now);
  void RunWarps(FieldClock::time_point now);
  void Close(Ending& ending, FieldClock::time_point now);
  void ApplyEncounterAction(const EncounterActionBody& action,
                            FieldClock::time_point now);
  // Delivers onEncounterEnd at once, for an encounter the close cut short
  void FailRunningEncounter(FieldInstanceEndReason reason,
                            FieldClock::time_point now);
  // Hands every queued encounter result to the owner and drops the events
  void DeliverEncounterEnds();
  // kEnded, and the mob pools stop reporting every spawn
  void MarkEncounterEnded();

  InstanceId id_;
  FieldInstanceConfig config_;
  int32_t return_field_;
  std::unique_ptr<FieldInstanceOwner> owner_;
  FieldManager* manager_;
  const FieldChannel* channel_;
  // Sorted by field id
  std::vector<std::unique_ptr<Field>> fields_;
  // Set by Finish, the only way out of kOpen
  std::optional<Ending> ending_;
  FieldClock::time_point created_;
  std::optional<FieldClock::time_point> deadline_;
  FieldClock::time_point empty_since_;
  std::vector<uint32_t> members_;
  std::vector<Timer> timers_;
  std::deque<FieldInstanceEvent> events_;
  std::vector<InstanceWarp> warps_;
  std::unique_ptr<Encounter> encounter_;
  EncounterActionQueue encounter_actions_;
  bool draining_encounter_ = false;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_FIELD_INSTANCE_H_
