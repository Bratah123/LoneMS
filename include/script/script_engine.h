#ifndef LONEMS_SCRIPT_SCRIPT_ENGINE_H_
#define LONEMS_SCRIPT_SCRIPT_ENGINE_H_

#include <lua.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <exception>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "game/field/field_instance.h"
#include "net/packet.h"
#include "script/compiled_script.h"
#include "script/conversation.h"
#include "script/script_library.h"
#include "script/script_message.h"
#include "script/script_vm.h"

namespace lonems::script {

struct ScriptEngineConfig {
  size_t memory_limit = 0;
  std::chrono::nanoseconds resume_budget{};
  std::chrono::nanoseconds direction_answer_timeout{};

  [[nodiscard]] static ScriptEngineConfig Default();
};

enum class StartError : uint8_t {
  kScriptNotFound,
  kLoadFailed,
};

// An event with a squad table, read when the scripts load
struct SquadEvent {
  std::string name;
  game::field::InstanceSquadConfig squad;
  const game::boss::BossEntryGroup* boss_entry = nullptr;
};

// A loaded scripts/event module: its table of hooks and one state table
inline constexpr std::string_view kEventLivesGoneHook = "onLivesGone";
inline constexpr std::string_view kEventItemDropHook = "onItemDrop";
inline constexpr std::string_view kEventPickUpHook = "onPickUp";
inline constexpr std::string_view kEventEscortHook = "onEscort";

enum class EventHook : uint8_t {
  kStart,
  kEnter,
  kLeave,
  kMobDie,
  kEscort,
  kItemDrop,
  kPickUp,
  kTimer,
  kEnd,
  kStageEnter,
  kStageClear,
  kReactorHit,
  kReactorDestroy,
  kSignal,
  kFail,
  kExitCheck,
  kEncounterEnd,
  kDefenseEnd,
  kLivesGone,
  kBanMap,
  kShooter,
  kCount,
};

inline constexpr size_t kEventHookCount = std::to_underlying(EventHook::kCount);

constexpr std::array<int, kEventHookCount> EmptyEventHookRefs() noexcept {
  std::array<int, kEventHookCount> refs{};
  refs.fill(LUA_NOREF);
  return refs;
}

struct EventScript {
  std::string path;
  int hooks_ref = LUA_NOREF;
  int state_ref = LUA_NOREF;
  std::array<int, kEventHookCount> hook_refs = EmptyEventHookRefs();
  bool has_lives_gone_hook = false;
  // Hooks a field calls often, skipped without a thread when absent
  bool has_item_drop_hook = false;
  bool has_pick_up_hook = false;
  bool has_escort_hook = false;
  game::field::FieldInstanceConfig config;

  [[nodiscard]] bool HasHook(EventHook hook) const noexcept {
    return hook_refs[std::to_underlying(hook)] != LUA_NOREF;
  }
};

// An argument an event hook gets after the instance
using EventValue = std::variant<int64_t, std::string_view>;

enum class AnswerResult : uint8_t {
  kAccepted,
  kEndChat,
  kRejected,
  kNoConversation,
  // A direction answer nothing waits for. The conversation stays open
  kDropped,
};

// Finishes the step of a script Tick resumed after its ask expired
using AskExpired =
    std::move_only_function<void(user::User&, ConversationHandle)>;

class ScriptEngine {
 public:
  ScriptEngine(std::shared_ptr<const ScriptSnapshot> snapshot,
               const ScriptEngineConfig& config);
  ~ScriptEngine();

  ScriptEngine(const ScriptEngine&) = delete;
  ScriptEngine& operator=(const ScriptEngine&) = delete;
  ScriptEngine(ScriptEngine&&) = delete;
  ScriptEngine& operator=(ScriptEngine&&) = delete;

  void SetSnapshot(std::shared_ptr<const ScriptSnapshot> snapshot);

  [[nodiscard]] std::expected<ConversationHandle, StartError> Start(
      ConversationStart start);
  AnswerResult Answer(ConversationHandle handle, net::InPacket& packet);
  void Cancel(ConversationHandle handle);
  void Tick(std::chrono::steady_clock::time_point now);
  void set_on_ask_expired(AskExpired callback) {
    on_ask_expired_ = std::move(callback);
  }

  [[nodiscard]] bool IsOpen(ConversationHandle handle) const;
  [[nodiscard]] std::optional<EndedAction> TakeEndAction(
      ConversationHandle handle);
  [[nodiscard]] size_t open_count() const { return open_count_; }
  [[nodiscard]] size_t memory_used() const { return vm_.memory_used(); }
  [[nodiscard]] const ScriptSnapshot& snapshot() const { return *snapshot_; }

  // Runs scripts/event/<name> and reads its fields, returnField,
  // returnPortal and timeLimit. Release the refs with ReleaseEvent
  [[nodiscard]] std::expected<EventScript, StartError> LoadEvent(
      std::string_view name, std::string owner);
  // False when the hook failed. A result takes its string return value
  bool CallEvent(const EventScript& script, std::string_view hook,
                 game::field::FieldInstance& instance, user::User* user,
                 std::span<const EventValue> args,
                 std::string* result = nullptr);
  bool CallEvent(const EventScript& script, EventHook hook,
                 game::field::FieldInstance& instance, user::User* user,
                 std::span<const EventValue> args,
                 std::string* result = nullptr);
  [[nodiscard]] std::optional<bool> CallEventPredicate(
      const EventScript& script, EventHook hook,
      game::field::FieldInstance& instance, std::span<const EventValue> args);
  void ReleaseEvent(EventScript& script);

  // The event's checked partyQuest in this snapshot, else null
  [[nodiscard]] std::shared_ptr<const game::field::PartyQuestDefinition>
  FindPartyQuest(std::string_view name) const;
  // True when the event declares a partyQuest that failed its checks
  [[nodiscard]] bool IsBrokenPartyQuest(std::string_view name) const;
  [[nodiscard]] std::span<
      const std::shared_ptr<const game::field::PartyQuestDefinition>>
  party_quests() const {
    return party_quests_;
  }
  [[nodiscard]] std::span<const game::field::InstanceGrantSkillSet>
  instance_granted_skills() const {
    return instance_granted_skills_;
  }
  [[nodiscard]] const SquadEvent* FindSquadEvent(std::string_view name) const;

  [[nodiscard]] static ScriptEngine& From(lua_State* state);

  int Ask(lua_State* thread, const ScriptSpeaker& speaker,
          ScriptMessage message);
  // Sends the LP 640 and waits for its answer, at most wait plus the timeout
  int AskDirection(lua_State* thread, DirectionMessage message,
                   const net::OutPacket& packet,
                   std::chrono::steady_clock::duration wait);
  int Require(lua_State* state);
  int End(lua_State* thread, EndAction action);

 private:
  struct LoadedChunk {
    uint32_t version = 0;
    int ref = LUA_NOREF;
  };
  struct PooledThread {
    lua_State* thread = nullptr;
    int ref = LUA_NOREF;
  };

  bool RunEventHook(const EventScript& script, int hook_ref,
                    std::string_view hook_name,
                    game::field::FieldInstance& instance, user::User* user,
                    std::span<const EventValue> args, std::string* result,
                    bool* returned_true = nullptr);
  PooledThread AcquireEventThread();
  void ReleaseEventThread(PooledThread pooled);
  void ClearEventThreadPool();

  Conversation& Acquire();
  [[nodiscard]] Conversation& OwnConversation(lua_State* thread);
  AnswerResult AnswerDirection(Conversation& conversation,
                               net::InPacket& packet);
  void ResumeExpired(ConversationHandle handle);
  // Runs the function and its arguments on top of the thread to the end. A
  // yield is an error. On success the results are left on the thread
  [[nodiscard]] bool RunToEnd(Conversation& conversation, int argument_count,
                              int result_count);
  Conversation* Find(ConversationHandle handle);
  [[nodiscard]] bool PushChunk(lua_State* thread, const CompiledScript& script);
  void Resume(Conversation& conversation, int argument_count);
  void Close(Conversation& conversation, bool aborted);
  void Recover(ConversationHandle handle, const std::exception& error,
               int main_top);
  void ResetChunks();
  void ResetModules();
  void LoadPartyQuests();
  // Parses while loading the registry, else takes the registry's entry
  [[nodiscard]] std::optional<std::string> ReadEventPartyQuest(
      lua_State* thread, int table, game::field::FieldInstanceConfig& config);

  ScriptVm vm_;
  ScriptEngineConfig config_;
  std::shared_ptr<const ScriptSnapshot> snapshot_;
  std::deque<Conversation> conversations_;
  std::vector<uint32_t> free_slots_;
  std::unordered_map<std::string, LoadedChunk> chunks_;
  int modules_ref_ = LUA_NOREF;
  size_t open_count_ = 0;
  std::chrono::steady_clock::time_point next_deadline_ =
      std::chrono::steady_clock::time_point::max();
  std::optional<std::pair<ConversationHandle, EndedAction>> ended_;
  AskExpired on_ask_expired_;
  std::vector<ConversationHandle> expired_asks_;
  std::vector<std::shared_ptr<const game::field::PartyQuestDefinition>>
      party_quests_;
  std::vector<std::string> broken_party_quests_;
  std::vector<game::field::InstanceGrantSkillSet> instance_granted_skills_;
  std::vector<SquadEvent> squad_events_;
  std::vector<PooledThread> event_thread_pool_;
  bool loading_party_quests_ = false;
};

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_SCRIPT_ENGINE_H_
