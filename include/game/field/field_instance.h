#ifndef LONEMS_GAME_FIELD_FIELD_INSTANCE_H_
#define LONEMS_GAME_FIELD_FIELD_INSTANCE_H_

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/field/encounter/encounter.h"
#include "game/field/field_state.h"
#include "game/field/instance_lives.h"
#include "game/field/party_quest/party_quest.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::boss {
struct BossEntryGroup;
}

namespace lonems::game::character {
class CharacterData;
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
  // A party quest failed and its grace ended
  kFailed,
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
  bool rewarded = false;
};

// A reactor of a party quest field changed state, by any source
struct InstanceReactorChanged {
  int32_t template_id = 0;
  ObjectId object_id = 0;
  // The Map.wz placement name, empty for a script's reactor
  std::string_view name;
  int32_t field_id = 0;
  // Zero for a drop no user made
  uint32_t character_id = 0;
  int32_t old_state = 0;
  int32_t state = 0;
  int16_t x = 0;
  int16_t y = 0;
  bool destroyed = false;
  bool broken = false;
};

enum class PartyQuestRequestKind : uint8_t {
  kClearStage,
  kFail,
  // A member asked to quit: everyone leaves immediately with no fail effects
  kQuit,
  kSignal,
  kEject,
  // The bound party's leader is now signal.character_id
  kLeaderChanged,
  // The current stage again, dropped once the run moved on
  kResetStage,
};

// A party quest change asked for outside an event hook, run in the tick
struct InstancePartyQuestRequest {
  PartyQuestRequestKind kind = PartyQuestRequestKind::kSignal;
  // The signal, or the requester and the fail or eject reason in name
  PartyQuestSignal signal;
  // A clear asked for this 0-based stage is dropped once the run moved on
  int32_t stage = -1;
};

struct InstanceTimerFired {
  std::string name;
};

// The encounter applied its End action
struct InstanceEncounterEnded {
  EncounterResult result = EncounterResult::kCleared;
};

// A field's DefenseGame ended: the Obelisk held every wave or fell
struct InstanceDefenseEnded {
  int32_t field_id = 0;
  bool cleared = false;
  int32_t waves_cleared = 0;
  int32_t life = 0;
};

enum class ShooterOutcome : uint8_t {
  kFail,
  kExit,
};
[[nodiscard]] std::string_view ShooterOutcomeName(ShooterOutcome outcome);

struct InstanceShooterEnded {
  uint32_t character_id = 0;
  ShooterOutcome outcome = ShooterOutcome::kFail;
};

// Queued by the instance's fields and handed to the owner in the field tick
using FieldInstanceEvent =
    std::variant<InstanceUserEntered, InstanceUserLeft, InstanceMobDied,
                 InstanceTimerFired, InstanceEncounterEnded,
                 InstanceReactorChanged, InstancePartyQuestRequest,
                 InstanceDefenseEnded, InstanceShooterEnded>;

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
  virtual void OnMemberLeaving(FieldInstance&, user::User&) {}
  virtual void OnMobDie(FieldInstance& instance,
                        const InstanceMobDied& mob) = 0;
  // Every hit a mob of the instance took, after damage adjustments
  virtual void OnMobDamaged(FieldInstance&, uint32_t, int64_t) {}
  virtual void OnEscortNode(FieldInstance&, uint32_t, int32_t, bool) {}
  // A reactor of the instance took an item the user dropped on it
  virtual void OnItemDrop(FieldInstance&, user::User&, int32_t, int32_t) {}
  [[nodiscard]] virtual bool HasPickUpHook() const { return false; }
  virtual void OnPickUp(FieldInstance&, user::User&, int32_t, bool) {}
  virtual void OnTimer(FieldInstance& instance, std::string_view name) = 0;
  // Once per started encounter: its End, or kFailed when the instance closes
  virtual void OnEncounterEnd(FieldInstance&, EncounterResult) {}
  virtual void OnDefenseEnd(FieldInstance&, const InstanceDefenseEnded&) {}
  // Once, while the users are still inside
  virtual void OnEnd(FieldInstance& instance,
                     FieldInstanceEndReason reason) = 0;

  // The first member to reach a party quest stage. Stages count from 1
  virtual void OnStageEnter(FieldInstance&, user::User&, int32_t) {}
  virtual void OnStageClear(FieldInstance&, int32_t) {}
  virtual void OnReactorHit(FieldInstance&, const InstanceReactorChanged&) {}
  virtual void OnReactorDestroy(FieldInstance&, const InstanceReactorChanged&) {
  }
  virtual void OnSignal(FieldInstance&, const PartyQuestSignal&) {}
  [[nodiscard]] virtual bool HasReactorHooks() const { return false; }
  [[nodiscard]] virtual bool OnBanMap(FieldInstance&, uint32_t, int32_t,
                                      int32_t) {
    return false;
  }
  [[nodiscard]] virtual bool HasShooterHook() const { return false; }
  virtual void OnShooter(FieldInstance&, uint32_t, ShooterOutcome) {}
  virtual void OnFail(FieldInstance&, std::string_view) {}
  // A refusal code name for a member taking a stage exit, else nullopt
  virtual std::optional<std::string> ExitCheck(FieldInstance&, int32_t,
                                               uint32_t) {
    return std::nullopt;
  }
  virtual void OnLivesGone(FieldInstance& instance);
};

struct InstanceEntryItem {
  int32_t item_id = 0;
  int32_t count = 0;
};

struct InstanceDeathReturn {
  int32_t field_id = 0;
  int32_t return_field_id = 0;
};

struct InstancePartyAdmission {
  int32_t field_id = 0;
  std::vector<uint32_t> roster;
};

struct InstanceSharedRoom {
  uint16_t capacity = 0;
  std::optional<uint8_t> entry_portal;
  std::string busy_text;
  std::string full_text;
};

enum class SharedRoomBlock : uint8_t {
  kBusy,
  kFull,
};

struct InstanceOutsideReactors {
  int32_t field_id = 0;
  std::vector<std::string> names;
  int32_t idle = 0;
  int32_t busy = 0;
};

inline constexpr size_t kInstanceGrantSkillJobCategories = 6;

using InstanceGrantSkills =
    std::array<int32_t, kInstanceGrantSkillJobCategories>;

struct InstanceGrantSkillSet {
  InstanceGrantSkills skills{};
  uint16_t learned_with_quest = 0;
};

// The event's squad table: members register in the lobby, then enter together
struct InstanceSquadConfig {
  uint16_t capacity = 0;
  std::chrono::seconds register_time{};
  uint16_t min_members = 1;
  int32_t lobby_field = 0;
};

struct FieldInstanceConfig {
  // Every field the instance holds, the first is where members enter
  std::vector<int32_t> field_ids;
  // Where members go when it ends. Unset: the entry field's forcedReturn
  std::optional<int32_t> return_field;
  uint8_t return_portal = 0;
  std::optional<std::chrono::seconds> time_limit;
  bool show_clock = false;
  bool revive_on_warp = false;
  // Off: no field enter, mob death or reactor script runs in its fields
  bool field_scripts = true;
  // A member's portal script request off its portal is answered as closed
  bool strict_portals = false;
  // A plain portal out of the instance leads to the return field instead
  bool exit_portals_return = false;
  std::optional<InstancePartyAdmission> whole_party_at_entry;
  // Logs only: the event script name, or the command that made it
  std::string name;
  const boss::BossEntryGroup* boss_entry = nullptr;
  // Set for a party quest event: the instance runs a PartyQuestRun
  std::shared_ptr<const PartyQuestDefinition> party_quest;
  PartyQuestStart party_quest_start;
  std::optional<InstanceLivesConfig> lives;
  std::vector<std::pair<std::string, int64_t>> encounter_params;
  std::optional<InstanceEntryItem> entry_item;
  std::vector<InstanceDeathReturn> death_returns;
  std::vector<int32_t> clear_diseases;
  std::vector<int32_t> drain_fields;
  std::vector<int32_t> non_lethal_drain_fields;
  InstanceGrantSkills grant_skills{};
  uint16_t grant_skills_quest = 0;
  std::optional<InstanceSharedRoom> shared_room;
  std::optional<InstanceOutsideReactors> outside_reactors;
  std::optional<InstanceSquadConfig> squad;
  // A member's familiar is dismissed on entry and may not be summoned inside
  bool no_familiar = false;
  bool scale_mobs_by_creator = false;
  int32_t creator_mob_level = 0;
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
  int32_t from_field_id = 0;
  bool carry_dead = false;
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
  // The caller checks the field exists and is not one of the instance's own
  void set_return_field(const int32_t field_id) {
    return_field_ = field_id;
    config_.return_portal = 0;
  }
  [[nodiscard]] uint8_t return_portal() const { return config_.return_portal; }
  [[nodiscard]] const boss::BossEntryGroup* boss_entry() const {
    return config_.boss_entry;
  }
  [[nodiscard]] std::optional<int64_t> EncounterParam(
      std::string_view key) const;
  [[nodiscard]] std::optional<int32_t> DeathReturnOverride(
      int32_t field_id) const;
  [[nodiscard]] bool DrainsPercentHpIn(int32_t field_id) const {
    return std::ranges::contains(config_.drain_fields, field_id);
  }
  [[nodiscard]] bool DrainsNonLethallyIn(int32_t field_id) const {
    return std::ranges::contains(config_.non_lethal_drain_fields, field_id);
  }
  [[nodiscard]] uint32_t party_id() const {
    return creator_party_id_.value_or(0);
  }
  void BindCreatorParty(uint32_t party_id);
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
  [[nodiscard]] std::optional<FieldClock::time_point> clock_end_in(
      int32_t field_id) const;
  // The users in the instance's field pools
  [[nodiscard]] size_t user_count() const;

  [[nodiscard]] std::span<const uint32_t> members() const { return members_; }
  [[nodiscard]] bool has_fixed_roster() const {
    return config_.whole_party_at_entry.has_value();
  }
  [[nodiscard]] std::span<const uint32_t> admission_roster() const {
    if (config_.whole_party_at_entry) {
      return config_.whole_party_at_entry->roster;
    }
    return {};
  }
  [[nodiscard]] bool IsMember(uint32_t character_id) const;
  // False when the instance is full or not open
  bool AddMember(uint32_t character_id, bool prepared_entry = false);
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
  void OnDefenseEnded(const InstanceDefenseEnded& defense);
  void OnReactorChanged(const InstanceReactorChanged& reactor);
  void DeliverEncounterReactorChange(const InstanceReactorChanged& reactor,
                                     FieldClock::time_point now);
  // False when the queue is full or the instance runs no party quest
  bool QueuePartyQuestRequest(InstancePartyQuestRequest request);
  bool QueueSignal(PartyQuestSignal signal);
  bool QueueShooterEnded(uint32_t character_id, ShooterOutcome outcome);
  [[nodiscard]] bool HandlesShooterOutcomes() const;
  [[nodiscard]] bool ReportsReactorChanges() const;
  // Before the user leaves the instance's fields for another place
  void OnMemberLeaving(user::User& user);
  [[nodiscard]] PartyQuestRun* party_quest() const {
    return party_quest_.get();
  }
  void OnUserDied(const user::User& user, int32_t field_id);
  [[nodiscard]] const InstanceLives* lives() const {
    return lives_ ? &*lives_ : nullptr;
  }
  [[nodiscard]] bool IsLivesField(int32_t field_id) const;
  [[nodiscard]] bool IsOutOfLivesIn(uint32_t character_id,
                                    int32_t field_id) const;
  [[nodiscard]] int32_t LivesLeft(uint32_t character_id) const;
  [[nodiscard]] bool CarriesDead(uint32_t character_id) const {
    return character_id != 0 && carrying_dead_character_ == character_id;
  }
  [[nodiscard]] int32_t Deaths(uint32_t character_id) const;

  // Replaces a timer of the same name. False when the timer list is full
  bool SetTimer(std::string_view name, std::chrono::milliseconds delay,
                FieldClock::time_point now);
  bool CancelTimer(std::string_view name);
  // A shorter time limit counts from now. Never past the maximum lifetime
  void SetTimeLimit(std::chrono::seconds limit, FieldClock::time_point now);
  // No deadline, and the shown clocks go
  void ClearTimeLimit();
  void AdjustTimeLimit(int32_t delta_seconds, int32_t cap_seconds,
                       FieldClock::time_point now);
  void QueueWarp(const InstanceWarp& warp);
  void ExitUser(user::User& user, FieldClock::time_point now);
  [[nodiscard]] bool runs_field_scripts() const {
    return config_.field_scripts;
  }
  [[nodiscard]] bool strict_portals() const { return config_.strict_portals; }
  [[nodiscard]] bool no_familiar() const { return config_.no_familiar; }
  [[nodiscard]] const InstanceSquadConfig* squad() const {
    return config_.squad ? &*config_.squad : nullptr;
  }
  [[nodiscard]] bool exit_portals_return() const {
    return config_.exit_portals_return;
  }
  // Where the running encounter sends a member through a portal of its field
  [[nodiscard]] std::optional<TransferTarget> RouteEncounterPortal(
      const user::User& user, const wz::Portal& portal,
      FieldClock::time_point now);
  // Where the running encounter sends a member's CP 85 for an explicit field
  [[nodiscard]] std::optional<TransferTarget> RouteRequestedTransfer(
      const user::User& user, int32_t requested_field,
      FieldClock::time_point now);
  // The first call wins, later ones change nothing
  void Finish(FieldInstanceEndReason reason);
  [[nodiscard]] const InstanceSharedRoom* shared_room() const {
    return config_.shared_room ? &*config_.shared_room : nullptr;
  }
  [[nodiscard]] bool entry_closed() const { return entry_closed_; }
  [[nodiscard]] std::optional<SharedRoomBlock> SharedRoomRefusal() const;
  void CloseSharedRoomEntry();
  [[nodiscard]] const InstanceOutsideReactors* outside_reactors() const {
    return config_.outside_reactors ? &*config_.outside_reactors : nullptr;
  }
  [[nodiscard]] bool outside_busy() const { return outside_busy_; }
  void SetOutsideBusy(bool busy);
  void ShowOutsideReactors(Field& field, bool busy) const;

  // Builds the encounter registered for the entry field and runs OnStart
  EncounterStartResult StartEncounter(FieldClock::time_point now);
  bool SignalEncounter(int32_t field_id, int32_t signal, int64_t value,
                       FieldClock::time_point now);
  [[nodiscard]] Encounter* encounter() const { return encounter_.get(); }
  [[nodiscard]] std::optional<EncounterResult> encounter_result() const {
    return encounter_result_;
  }
  [[nodiscard]] bool encounter_cleared() const {
    return encounter_result_ == EncounterResult::kCleared;
  }
  // The encounter while it runs (started, not ended, instance open)
  [[nodiscard]] Encounter* running_encounter() const;
  [[nodiscard]] Encounter* reactor_encounter() const;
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

  struct GrantedInstanceSkill {
    uint32_t character_id = 0;
    int32_t skill_id = 0;
  };

  void CheckDeadlines(FieldClock::time_point now);
  [[nodiscard]] FieldClock::time_point LifetimeEnd() const;
  void ApplyOutsideReactors(bool busy) const;
  void FireTimers(FieldClock::time_point now);
  void QueueEvent(FieldInstanceEvent event);
  // The run's part of an event, before the owner's hook
  void RunPartyQuest(const FieldInstanceEvent& event,
                     FieldClock::time_point now);
  void CallOwner(const FieldInstanceEvent& event);
  void DrainEvents(FieldClock::time_point now);
  void CheckLivesGone();
  void CountLivesDeath(InstanceLives& lives, uint32_t character_id,
                       int32_t field_id);
  void CancelLeavingUserDiseases(const user::User& user) const;
  void GrantInstanceSkill(uint32_t character_id);
  void RevokeInstanceSkill(user::User& user);
  void RunWarps(FieldClock::time_point now);
  [[nodiscard]] static bool IsDeadOrDoomed(const user::User& user);
  void WarpUser(user::User& user, TransferTarget target,
                FieldClock::time_point now);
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
  // Before fields_, whose mob pools point at its scaler
  std::unique_ptr<PartyQuestRun> party_quest_;
  std::optional<mob::ChangeableMobScaler> creator_mob_scaler_;
  // Sorted by field id
  std::vector<std::unique_ptr<Field>> fields_;
  // Set by Finish, the only way out of kOpen
  std::optional<Ending> ending_;
  FieldClock::time_point created_;
  std::optional<FieldClock::time_point> deadline_;
  FieldClock::time_point empty_since_;
  std::vector<uint32_t> members_;
  std::vector<GrantedInstanceSkill> granted_skills_;
  std::optional<uint32_t> creator_party_id_;
  std::vector<Timer> timers_;
  std::deque<FieldInstanceEvent> events_;
  std::vector<InstanceWarp> warps_;
  std::unique_ptr<Encounter> encounter_;
  std::optional<EncounterResult> encounter_result_;
  EncounterActionQueue encounter_actions_;
  bool draining_encounter_ = false;
  uint32_t carrying_dead_character_ = 0;
  std::optional<InstanceLives> lives_;
  bool lives_check_pending_ = false;
  bool lives_gone_ = false;
  bool lives_gone_awaits_revive_ = false;
  bool entry_closed_ = false;
  bool outside_busy_ = false;
};

[[nodiscard]] bool SyncInstanceGrantedSkills(
    character::CharacterData& data,
    std::span<const InstanceGrantSkillSet> skill_sets);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_FIELD_INSTANCE_H_
