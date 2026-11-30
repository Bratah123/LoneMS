#ifndef LONEMS_GAME_FIELD_PARTY_QUEST_PARTY_QUEST_H_
#define LONEMS_GAME_FIELD_PARTY_QUEST_PARTY_QUEST_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "game/character/character_data.h"
#include "game/constants/instance/party_quest_constants.h"
#include "game/inventory/inventory_change.h"
#include "game/mob/changeable_mob.h"
#include "world/party/party.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {

using FieldClock = std::chrono::steady_clock;

class Field;
class FieldInstance;
class FieldManager;
struct PqEntryGroup;
struct InstanceMobDied;
struct InstanceReactorChanged;
struct InstancePartyQuestRequest;

enum class StageClearKind : uint8_t {
  // No live mob in the stage field
  kKill,
  // Every listed template killed often enough in the stage field
  kKillCount,
  // Enough reactors of a template reached a state, or were destroyed
  kReactor,
  // instance:clearStage or user.partyQuest:clearStage
  kScript,
  // Kills of any listed template, summed, reach the stage's kill_total
  kKillTotal,
};

// A StageReactorGoal state that counts destroyed reactors
inline constexpr int32_t kReactorGoalDestroyed = -1;

struct StageKillGoal {
  int32_t template_id = 0;
  int32_t count = 0;
};

struct StageReactorGoal {
  int32_t template_id = 0;
  int32_t state = kReactorGoalDestroyed;
  int32_t count = 1;
};

// A Map.wz portal that stays closed until its stage clears, then leads on
struct StageExit {
  std::string portal;
  int32_t to = 0;
  // To a shared field outside the run, which the run survives
  bool leaves = false;
};

// A named Map.wz reactor the clear moves to a state
struct StageReveal {
  std::string name;
  int32_t state = 0;
};

struct PartyQuestStage {
  int32_t field_id = 0;
  std::optional<std::chrono::seconds> time_limit;
  StageClearKind clear = StageClearKind::kScript;
  std::vector<StageKillGoal> kill_goals;
  // kKillTotal: the kills of every kill_goals template together
  int32_t kill_total = 0;
  // Damage dealt to mobs in the stage field that clears it too, 0 for none
  int64_t damage_goal = 0;
  // A floor a practice run may hold
  bool practice = false;
  StageReactorGoal reactor_goal;
  std::vector<StageExit> exits;
  int32_t exp = 0;
  // Of each member's EXP to the next level
  int32_t exp_percent = 0;
  // Its clock's expiry finishes the run
  bool reward = false;
  // Last stage: the party stays after the clear and leaves by itself
  bool stay_after_clear = false;
  std::vector<StageReveal> reveals;
  // Named Map.wz objs the clear shows with state 0, LP 395
  std::vector<std::string> gate_objs;
  // LP 380 paths the clear plays instead of the party quest defaults
  std::string clear_screen;
  std::string clear_sound;
  // Skips the stage clear banner and sound (for open entrance or exit rooms)
  bool silent_clear = false;
  bool show_clock = true;
};

enum class PartyQuestLeaderLeave : uint8_t {
  kContinue,
  kFail,
};

// partyQuest.mobScaling: "party" takes the buffed rows, "partyRows" the plain
enum class PartyQuestMobScaling : uint8_t {
  kNone,
  kPartyBuffed,
  kPartyRows,
};

// Server-only. What each member gains once when the run's play is cleared
struct PartyQuestClearReward {
  int32_t meso = 0;
  // Before the NX rate
  int32_t nx_credit = 0;
  int32_t maple_point = 0;
  int32_t vote_point = 0;
  int32_t donation_point = 0;
  std::vector<inventory::ItemDelta> items;

  [[nodiscard]] bool empty() const {
    return meso == 0 && nx_credit == 0 && maple_point == 0 && vote_point == 0 &&
           donation_point == 0 && items.empty();
  }
};

// Server-only. An event script's partyQuest and stages tables, WZ-checked
struct PartyQuestDefinition {
  std::string name;
  // 0: no PQuest.img entry, the script gives every limit
  int32_t pquest = 0;
  std::vector<int32_t> fields;
  int32_t return_field = 0;
  std::vector<int32_t> entry_fields;
  bool leader_only = true;
  bool whole_party = false;
  bool solo = false;
  bool prepared_entry = false;
  const PqEntryGroup* pq_entry = nullptr;
  uint16_t record_daily_quest = 0;
  // A timed record limit, only for a PQuest.img entry with no dailyChallenge
  int32_t record_daily_limit = 0;
  // daily.key: one timed record several events count together, else pq.<name>
  std::string daily_key;
  // PQuest.img dailyChallenge: the QR the Dimensional Mirror counts
  uint16_t daily_challenge = 0;
  uint16_t required_quest = 0;
  bool rejoin = false;
  bool close_below_min = true;
  // The first member into a newly started stage brings the rest inside
  bool pull_party = false;
  // The run ends in the entry field the leader started it from
  bool return_to_entry_field = false;
  PartyQuestLeaderLeave leader_leave = PartyQuestLeaderLeave::kContinue;
  PartyQuestMobScaling mob_scaling = PartyQuestMobScaling::kNone;
  bool show_clock = true;
  std::vector<int32_t> items;
  std::vector<int32_t> shared_pickups;
  uint16_t clear_record = 0;
  // Pub's Party Points each member gains from a cleared run, 0 for none
  int32_t party_points = 0;
  // Seconds between two stat change items in the run's fields, 0 for none
  int32_t consume_item_cool_time = 0;
  PartyQuestClearReward clear_reward;
  int32_t member_min = 1;
  int32_t member_max = 1;
  int32_t level_min = 1;
  // 0: no upper limit
  int32_t level_max = 0;
  // partyQuest.levelMin / levelMax, over the PQuest.img band
  std::optional<int32_t> script_level_min;
  std::optional<int32_t> script_level_max;
  // partyQuest.memberMin / memberMax, over the PQuest.img limits
  std::optional<int32_t> script_member_min;
  std::optional<int32_t> script_member_max;
  // The whole run's clock: partyQuest.timeLimit, else PQuest.img timeOut
  std::optional<std::chrono::seconds> time_limit;
  std::vector<PartyQuestStage> stages;

  // The 0-based stage held in the field, else -1
  [[nodiscard]] int32_t StageIndexOf(int32_t field_id) const;
  [[nodiscard]] bool IsEntryField(int32_t field_id) const;
  [[nodiscard]] bool IsStripItem(int32_t item_id) const;
};

// Adds the PQuest.img limits and checks ids. The reason it cannot run
[[nodiscard]] std::optional<std::string> CompletePartyQuestDefinition(
    PartyQuestDefinition& definition);

enum class PartyQuestRefusal : uint8_t {
  kNoParty,
  kNotLeader,
  kNotInEntryField,
  kTooFew,
  kTooMany,
  kWholeParty,
  kLevelTooLow,
  kLevelTooHigh,
  kDailyLimit,
  kRequiredQuest,
  kBusy,
  kInAnotherRun,
  kAlreadyRunning,
  kChannelFull,
  kTooFast,
  kUnavailable,
  // PartyQuestRules::CheckMember refused a member, with its own line
  kMemberRule,
};
// The name scripts/lib/party_quest.luau keys its lines by
[[nodiscard]] std::string_view PartyQuestRefusalName(PartyQuestRefusal refusal);

struct PartyQuestBlock {
  PartyQuestRefusal refusal = PartyQuestRefusal::kUnavailable;
  // The member it is about, else empty. kMemberRule: the rules' line
  std::string name;
};
// Channel entry in a run's return field or fields takes that run's items
void StripPartyQuestItems(
    user::User& user,
    std::span<const std::shared_ptr<const PartyQuestDefinition>> definitions);
// The system chat line a refused start shows the requester
[[nodiscard]] std::string PartyQuestBlockText(const PartyQuestBlock& block);

// The members who go in, the requester first
struct PartyQuestAdmission {
  std::array<user::User*, world::party::kMaxPartyMembers> members{};
  size_t count = 0;
  uint32_t party_id = 0;
  // The average level, the changeable mobs' level when the PQ scales them
  int32_t mob_level = 1;

  [[nodiscard]] std::span<user::User* const> users() const {
    return std::span(members).first(count);
  }
};

struct PartyQuestEntryOptions {
  bool ignore_daily = false;
  bool ignore_entry_field = false;
};

// Checked by the dialog and again when the run starts
[[nodiscard]] std::expected<PartyQuestAdmission, PartyQuestBlock>
CheckPartyQuestEntry(const PartyQuestDefinition& definition,
                     user::User& requester, const FieldManager& manager,
                     PartyQuestEntryOptions options);

// Entries counted today, 0 when the record is from another day
[[nodiscard]] int32_t PartyQuestDailyCount(
    const character::CharacterData& data,
    const PartyQuestDefinition& definition,
    std::chrono::system_clock::time_point now);
// The tooltip's limit, or the record limit. 0: no daily limit
[[nodiscard]] int32_t PartyQuestDailyLimit(
    const PartyQuestDefinition& definition);
// The QR count back to 0 and its day to today when the day changed
void NormalizePartyQuestDaily(user::User& user, uint16_t daily_challenge,
                              std::chrono::system_clock::time_point now);
// Memory only, before SetField: every PQuest.img dailyChallenge record
void NormalizePartyQuestDailyOnLoad(character::CharacterData& data,
                                    std::chrono::system_clock::time_point now);
void ChargePartyQuestDaily(user::User& user,
                           const PartyQuestDefinition& definition,
                           std::chrono::system_clock::time_point now);
// Sets the count, for !pq daily
void SetPartyQuestDailyCount(user::User& user,
                             const PartyQuestDefinition& definition,
                             int32_t count,
                             std::chrono::system_clock::time_point now);

// How the run was made, from StartEvent or !pq start
struct PartyQuestStart {
  uint32_t party_id = 0;
  uint32_t leader_id = 0;
  int32_t mob_level = 1;
  bool charge_daily = true;
  std::vector<int32_t> options;
  // A practice run the rules pay nothing for
  bool practice = false;
};

enum class PartyQuestPhase : uint8_t {
  kRunning,
  // In a reward stage: the clear is recorded, its clock ends the run
  kReward,
  // Fail effects shown, everyone leaves when the grace ends
  kFailing,
  // The last clear's clock ended or the run was finished
  kFinishing,
};

// Its portal name points into the loaded Map.wz data
struct ClosedPortal {
  int32_t field_id = 0;
  std::string_view portal;
};

// One instance:signal or user.partyQuest:signal argument
using PartyQuestSignalArg = std::variant<int64_t, std::string>;

struct PartyQuestSignal {
  std::string name;
  uint32_t character_id = 0;
  std::array<PartyQuestSignalArg, constants::kMaxPartyQuestSignalArgs> args{};
  size_t arg_count = 0;
};

class PartyQuestRun;

// A PQ's C++ numbers a script should not own. Every hook defaults to none
class PartyQuestRules {
 public:
  PartyQuestRules() = default;
  virtual ~PartyQuestRules() = default;
  PartyQuestRules(const PartyQuestRules&) = delete;
  PartyQuestRules& operator=(const PartyQuestRules&) = delete;
  PartyQuestRules(PartyQuestRules&&) = delete;
  PartyQuestRules& operator=(PartyQuestRules&&) = delete;

  virtual void Configure(const PartyQuestStart&) {}
  virtual void PrepareField(Field&) {}
  [[nodiscard]] virtual int32_t ResolveField(const int32_t field_id) const {
    return field_id;
  }
  virtual void OnUserEntered(const FieldInstance&, user::User&, int32_t) {}
  // After the stage start the entry caused, so the run clock is already set
  virtual void OnUserShown(FieldInstance&, user::User&, int32_t) {}
  virtual void OnAdmitted(const FieldInstance&, user::User&) {}
  virtual void OnMemberLeaving(user::User&) {}
  // A member the entry check admits, else the refusal line
  [[nodiscard]] virtual std::optional<std::string> CheckMember(
      const user::User&) const {
    return std::nullopt;
  }
  // Asked each time a member takes a stage portal, so it may follow run state
  [[nodiscard]] virtual StageExit ResolveExit(const FieldInstance&,
                                              const StageExit& exit) const {
    return exit;
  }
  // A member takes a leaves exit, before it is moved out of the run
  virtual void OnLeavesExit(FieldInstance&, user::User&, const StageExit&) {}
  // After the clear effects, before the owner's onStageClear. 0-based
  virtual void OnStageCleared(FieldInstance&, int32_t) {}
  // A mob of the run died, before the stage counts it
  virtual void OnMobDied(FieldInstance&, const InstanceMobDied&) {}
  // The run failed, before its grace. Deaths still arrive during the grace
  virtual void OnRunFailed(FieldInstance&, std::string_view) {}
  // Once per instance tick, after the kill counts
  virtual void FlushDisplay(FieldInstance&) {}

  // Once, before the first member enters
  virtual void OnRunStart(PartyQuestRun& run) { static_cast<void>(run); }
  // The level the run's changeable mobs scale to from the party's average
  [[nodiscard]] virtual int32_t MobLevel(const int32_t average) const {
    return average;
  }
  // What one member gains from a stage's or a script's EXP grant
  [[nodiscard]] virtual int64_t ExpGain(const user::User& user,
                                        const int64_t exp) const {
    static_cast<void>(user);
    return exp;
  }
  // Changes one member's clearReward copy, before the NX rate
  virtual void AdjustClearReward(const user::User& user,
                                 PartyQuestClearReward& reward) const {
    static_cast<void>(user);
    static_cast<void>(reward);
  }
};

using PartyQuestRulesFactory = std::unique_ptr<PartyQuestRules> (*)();

template <class Type>
std::unique_ptr<PartyQuestRules> MakePartyQuestRules() {
  return std::make_unique<Type>();
}

// Static init, or an E2E fixture between two freezes
void RegisterPartyQuestRules(std::string_view event,
                             PartyQuestRulesFactory factory,
                             std::string_view name);
// Sorts the table and drops an event registered twice
[[nodiscard]] bool FreezePartyQuestRules();
// The rules registered for an event script, null for none
[[nodiscard]] std::unique_ptr<PartyQuestRules> CreatePartyQuestRules(
    std::string_view event);

// Server-only. Its FieldInstance runs it before the owner's hook
class PartyQuestRun {
 public:
  PartyQuestRun(std::shared_ptr<const PartyQuestDefinition> definition,
                const PartyQuestStart& start);

  [[nodiscard]] const PartyQuestDefinition& definition() const {
    return *definition_;
  }
  [[nodiscard]] uint32_t party_id() const { return party_id_; }
  [[nodiscard]] PartyQuestRules* rules() const { return rules_.get(); }
  void CommitAdmission(const FieldInstance& instance, user::User& user,
                       std::chrono::system_clock::time_point now) const;
  [[nodiscard]] bool charge_daily() const { return charge_daily_; }
  [[nodiscard]] PartyQuestPhase phase() const { return phase_; }
  // 0-based. -1 before the first member reaches stage 1
  [[nodiscard]] int32_t stage() const { return stage_; }
  [[nodiscard]] bool IsCleared(int32_t stage) const;
  [[nodiscard]] uint16_t KillCount(uint32_t character_id) const;
  [[nodiscard]] mob::ChangeableMobScaler* mob_scaler() {
    return mob_scaler_ ? &*mob_scaler_ : nullptr;
  }
  [[nodiscard]] std::span<const ClosedPortal> closed_portals() const {
    return std::span(closed_).first(closed_count_);
  }

  [[nodiscard]] bool IsPortalClosed(int32_t field_id,
                                    std::string_view portal) const;
  // A declared exit of the field's stage, else null
  [[nodiscard]] const StageExit* FindExit(int32_t field_id,
                                          std::string_view portal) const;
  // False when the closed set is full
  bool ClosePortal(int32_t field_id, std::string_view portal);
  void OpenPortal(int32_t field_id, std::string_view portal);

  void OnUserEntered(FieldInstance& instance, user::User& user,
                     int32_t field_id, FieldClock::time_point now);
  void OnUserLeft(FieldInstance& instance, uint32_t character_id,
                  FieldClock::time_point now);
  void OnMobDied(FieldInstance& instance, const InstanceMobDied& mob,
                 FieldClock::time_point now);
  // A hit a member dealt in the current stage's field, for its damage goal
  void OnMobDamaged(FieldInstance& instance, uint32_t attacker, int64_t damage);
  void OnReactorChanged(FieldInstance& instance,
                        const InstanceReactorChanged& reactor,
                        FieldClock::time_point now);
  void OnRequest(FieldInstance& instance,
                 const InstancePartyQuestRequest& request,
                 FieldClock::time_point now);
  // A stage clock that ended. True when the run took the expiry
  bool OnDeadline(FieldInstance& instance, FieldClock::time_point now);
  // LP 404 to each member whose count changed, once per tick
  void FlushKillCounts(FieldInstance& instance);
  // Synchronous, while the user still stands in one of the run's fields
  void OnMemberLeaving(FieldInstance& instance, user::User& user);
  // A leaves exit taken after the play is cleared skips the reward stage
  void RecordClearAtLeavesExit(user::User& user);
  // The user is in the bound party, or the run is bound to none
  [[nodiscard]] bool IsBoundTo(const user::User& user) const;
  [[nodiscard]] uint32_t leader_id() const { return leader_id_; }
  // After the entry warps: fewer members than memberMin landed
  void CheckMemberCountAfterEntry(FieldInstance& instance,
                                  FieldClock::time_point now);

  void ClearStage(FieldInstance& instance, FieldClock::time_point now);
  void Fail(FieldInstance& instance, std::string_view reason,
            FieldClock::time_point now);
  // Closes the run immediately and warps every member out, with no clear record
  void Quit(FieldInstance& instance, uint32_t character_id);
  // Ends after the grace, with no fail effects
  void Finish(FieldInstance& instance, FieldClock::time_point now);
  // Records the clear and keeps the run open until the run clock ends
  void StayAfterClear(FieldInstance& instance, FieldClock::time_point now);
  // !pq start: everyone inside goes where the earlier stage's exit leads
  void JumpToStage(FieldInstance& instance, int32_t stage,
                   FieldClock::time_point now);
  // The current stage again: its mobs, reactors, counters and portals reset
  void ResetStage(FieldInstance& instance, FieldClock::time_point now);
  // A command skipped play, so the run's clear sets no best time
  void MarkUntimed() { untimed_ = true; }
  [[nodiscard]] int64_t stage_damage() const { return stage_damage_; }
  [[nodiscard]] std::optional<FieldClock::time_point> run_end() const {
    return run_end_;
  }
  [[nodiscard]] int32_t stage_kill_total() const { return kill_total_; }
  // Each member inside, or in one field, with LP 380 type 21
  void GainPartyExp(FieldInstance& instance, int64_t exp, int32_t percent,
                    std::optional<int32_t> field_id);
  // The EXP the member gained, 0 at max level
  int64_t GainExp(user::User& user, int64_t exp, int32_t percent);

 private:
  struct KillCountEntry {
    uint32_t character_id = 0;
    uint16_t count = 0;
    bool dirty = false;
  };

  void StartStage(FieldInstance& instance, int32_t stage,
                  FieldClock::time_point now);
  // Every member inside but the arrival, to the stage field
  static void PullParty(FieldInstance& instance, uint32_t arrival_id,
                        int32_t field_id);
  void ShowRunTo(FieldInstance& instance, user::User& user,
                 int32_t field_id) const;
  void CheckKillClear(FieldInstance& instance, int32_t stage,
                      FieldClock::time_point now);
  void AddKill(uint32_t character_id);
  static void Eject(FieldInstance& instance, uint32_t character_id,
                    std::string_view reason);
  void CheckBelowMin(FieldInstance& instance, FieldClock::time_point now);
  // The sooner of the stage's and the run's end, or none when neither runs
  void ShowStageClock(FieldInstance& instance,
                      std::optional<FieldClock::time_point> stage_end,
                      FieldClock::time_point now);
  void RecordClear(user::User& user);
  // What does not fit the bags goes to the reward box
  void PayClearReward(user::User& user) const;
  void RecordBestTime(user::User& user) const;
  // Once, when the play ends cleared: the finish, or a reward stage's start
  void MarkPlayCleared(FieldClock::time_point now);
  // The last stage that is not a reward stage is cleared
  [[nodiscard]] bool IsPlayCleared() const;
  void EndAfterGrace(FieldInstance& instance, PartyQuestPhase phase,
                     FieldClock::time_point now);

  std::shared_ptr<const PartyQuestDefinition> definition_;
  uint32_t party_id_ = 0;
  uint32_t leader_id_ = 0;
  bool charge_daily_ = true;
  bool practice_ = false;
  PartyQuestPhase phase_ = PartyQuestPhase::kRunning;
  int32_t stage_ = -1;
  std::array<bool, constants::kMaxPartyQuestStages> cleared_{};
  // Kills toward the current stage's goals, by goal index
  std::array<int32_t, constants::kMaxPartyQuestStageGoals> goal_kills_{};
  int32_t reactor_goal_count_ = 0;
  int32_t kill_total_ = 0;
  int64_t stage_damage_ = 0;
  bool damage_clear_queued_ = false;
  std::array<ClosedPortal, constants::kMaxPartyQuestClosedPortals> closed_{};
  size_t closed_count_ = 0;
  std::array<KillCountEntry, world::party::kMaxPartyMembers> kill_counts_{};
  // Members whose clearRecord this run already counted
  std::array<uint32_t, world::party::kMaxPartyMembers> recorded_{};
  std::optional<mob::ChangeableMobScaler> mob_scaler_;
  std::unique_ptr<PartyQuestRules> rules_;
  // Set when the first stage starts
  std::optional<FieldClock::time_point> run_end_;
  std::optional<FieldClock::time_point> run_start_;
  std::optional<FieldClock::duration> play_time_;
  bool untimed_ = false;
};

enum class PartyQuestPortalResult : uint8_t {
  kNotRunPortal,
  // Refused with LP 371 or warped through a declared exit
  kAnswered,
};
// CP 85 / 244 on a closed run portal or a declared stage exit
[[nodiscard]] PartyQuestPortalResult TakePartyQuestPortal(
    user::User& user, std::string_view portal_name, FieldManager& manager,
    FieldClock::time_point now);

}  // namespace lonems::game::field

#define LONEMS_PARTY_QUEST_RULES_CONCAT_INNER(a, b) a##b
#define LONEMS_PARTY_QUEST_RULES_CONCAT(a, b) \
  LONEMS_PARTY_QUEST_RULES_CONCAT_INNER(a, b)

#define LONEMS_PARTY_QUEST_RULES_IMPL(counter, Type, event)               \
  [[maybe_unused]] static const bool LONEMS_PARTY_QUEST_RULES_CONCAT(     \
      kLoneMSPartyQuestRulesRegistered, counter) = [] {                   \
    ::lonems::game::field::RegisterPartyQuestRules(                       \
        event, &::lonems::game::field::MakePartyQuestRules<Type>, #Type); \
    return true;                                                          \
  }()

#define LONEMS_PARTY_QUEST_RULES(Type, event) \
  LONEMS_PARTY_QUEST_RULES_IMPL(__COUNTER__, Type, event)

#endif  // LONEMS_GAME_FIELD_PARTY_QUEST_PARTY_QUEST_H_
