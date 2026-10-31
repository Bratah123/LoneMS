#ifndef LONEMS_SCRIPT_SCRIPT_ENGINE_H_
#define LONEMS_SCRIPT_SCRIPT_ENGINE_H_

#include <lua.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <exception>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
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
  std::chrono::nanoseconds answer_timeout{};

  [[nodiscard]] static ScriptEngineConfig Default();
};

enum class StartError : uint8_t {
  kScriptNotFound,
  kLoadFailed,
};

enum class EventHook : uint8_t {
  kStart = 0,
  kEnter = 1,
  kLeave = 2,
  kMobDie = 3,
  kTimer = 4,
  kEnd = 5,
  kEncounterEnd = 6,
};

[[nodiscard]] constexpr uint8_t EventHookBit(const EventHook hook) {
  return static_cast<uint8_t>(uint8_t{1} << std::to_underlying(hook));
}

// A loaded scripts/event module: its table of hooks and one state table
struct EventScript {
  std::string path;
  int hooks_ref = LUA_NOREF;
  int state_ref = LUA_NOREF;
  uint8_t hook_mask = 0xFF;
  game::field::FieldInstanceConfig config;
};

// An argument an event hook gets after the instance
using EventValue = std::variant<int64_t, std::string_view>;

enum class AnswerResult : uint8_t {
  kAccepted,
  kEndChat,
  kRejected,
  kNoConversation,
};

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

  [[nodiscard]] bool IsOpen(ConversationHandle handle) const;
  [[nodiscard]] std::optional<EndAction> TakeEndAction(
      ConversationHandle handle);
  [[nodiscard]] size_t open_count() const { return open_count_; }
  [[nodiscard]] size_t memory_used() const { return vm_.memory_used(); }
  [[nodiscard]] const ScriptSnapshot& snapshot() const { return *snapshot_; }

  // Runs scripts/event/<name> and reads its fields, returnField,
  // returnPortal and timeLimit. Release the refs with ReleaseEvent
  [[nodiscard]] std::expected<EventScript, StartError> LoadEvent(
      std::string_view name, std::string owner);
  // Calls one hook, if the script has it. False when the hook failed
  bool CallEvent(const EventScript& script, std::string_view hook,
                 game::field::FieldInstance& instance, user::User* user,
                 std::span<const EventValue> args);
  bool CallEvent(const EventScript& script, EventHook hook,
                 game::field::FieldInstance& instance, user::User* user,
                 std::span<const EventValue> args);
  void ReleaseEvent(EventScript& script);

  [[nodiscard]] static ScriptEngine& From(lua_State* state);

  int Ask(lua_State* thread, const ScriptSpeaker& speaker,
          ScriptMessage message);
  int Require(lua_State* state);
  int End(lua_State* thread, EndAction action);

 private:
  struct LoadedChunk {
    uint32_t version = 0;
    int ref = LUA_NOREF;
  };

  Conversation& Acquire();
  lua_State* PrepareThread(Conversation& conversation, int expected_globals);
  void FinishThreadSandbox(lua_State* thread) const;
  bool CallEventImpl(const EventScript& script, const char* hook_name,
                     game::field::FieldInstance& instance, user::User* user,
                     std::span<const EventValue> args);
  // Runs the function and its arguments on top of the thread to the end. A
  // yield is an error. On success the results are left on the thread
  [[nodiscard]] bool RunToEnd(Conversation& conversation, int argument_count,
                              int result_count);
  Conversation* Find(ConversationHandle handle);
  [[nodiscard]] bool PushChunk(lua_State* thread, const CompiledScript& script);
  void Resume(Conversation& conversation, int argument_count);
  void Close(Conversation& conversation, bool allow_recycle = true);
  void Recover(ConversationHandle handle, const std::exception& error,
               int main_top);
  void ResetChunks();
  void ResetModules();

  ScriptVm vm_;
  ScriptEngineConfig config_;
  std::shared_ptr<const ScriptSnapshot> snapshot_;
  std::deque<Conversation> conversations_;
  std::vector<uint32_t> free_slots_;
  std::vector<LoadedChunk> chunks_;
  int modules_ref_ = LUA_NOREF;
  int sandbox_metatable_ref_ = LUA_NOREF;
  size_t open_count_ = 0;
  std::optional<std::pair<ConversationHandle, EndAction>> ended_;
};

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_SCRIPT_ENGINE_H_
