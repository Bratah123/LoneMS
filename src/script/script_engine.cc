#include "script/script_engine.h"

#include <lua.h>
#include <lualib.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <expected>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

#include "game/field/field_instance.h"
#include "net/packet.h"
#include "net/packets/script/script_man_packet.h"
#include "script/binding/binding.h"
#include "script/binding/instance.h"
#include "script/binding/npc.h"
#include "script/binding/user.h"
#include "script/compiled_script.h"
#include "script/conversation.h"
#include "script/script_library.h"
#include "script/script_message.h"
#include "server/server_config.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::script {

namespace {

constexpr size_t kMaxSayPages = 32;
constexpr size_t kStartHeadroom = size_t{64} << 10U;
constexpr uint32_t kMaxPooledThreads = 64;
constexpr size_t kMaxRetainedDialogText = 1024;

void SendMessage(Conversation& conversation, const ScriptSpeaker& speaker,
                 const ScriptMessage& message) {
  if (conversation.sink) {
    conversation.sink(
        net::packets::script_man::ScriptMessage(speaker, message));
  }
}

template <ScriptObject T>
void SetEnvField(lua_State* thread, const char* name,
                 const std::optional<T>& value) {
  if (value) {
    PushObject(thread, *value);
    lua_rawsetfield(thread, 1, name);
  }
}

void AssignRetaining(std::string& dst, std::string&& src) {
  if (src.size() <= dst.capacity()) {
    dst.assign(src);
  } else {
    dst = std::move(src);
  }
}

constexpr const char* EventHookName(const EventHook hook) {
  switch (hook) {
    case EventHook::kStart:
      return "onStart";
    case EventHook::kEnter:
      return "onEnter";
    case EventHook::kLeave:
      return "onLeave";
    case EventHook::kMobDie:
      return "onMobDie";
    case EventHook::kTimer:
      return "onTimer";
    case EventHook::kEnd:
      return "onEnd";
    case EventHook::kEncounterEnd:
      return "onEncounterEnd";
  }
  return "";
}

std::optional<EventHook> ParseEventHook(const std::string_view hook) {
  switch (hook.size()) {
    case 5:
      if (hook == "onEnd") {
        return EventHook::kEnd;
      }
      break;
    case 7:
      if (hook == "onStart") {
        return EventHook::kStart;
      }
      if (hook == "onEnter") {
        return EventHook::kEnter;
      }
      if (hook == "onLeave") {
        return EventHook::kLeave;
      }
      if (hook == "onTimer") {
        return EventHook::kTimer;
      }
      break;
    case 8:
      if (hook == "onMobDie") {
        return EventHook::kMobDie;
      }
      break;
    case 14:
      if (hook == "onEncounterEnd") {
        return EventHook::kEncounterEnd;
      }
      break;
    default:
      break;
  }
  return std::nullopt;
}

uint8_t ProbeEventHookMask(lua_State* thread, const int table) {
  static constexpr std::array kHooks = {
      EventHook::kStart,   EventHook::kEnter, EventHook::kLeave,
      EventHook::kMobDie,  EventHook::kTimer, EventHook::kEnd,
      EventHook::kEncounterEnd,
  };
  uint8_t mask = 0;
  for (const EventHook hook : kHooks) {
    lua_getfield(thread, table, EventHookName(hook));
    if (lua_isfunction(thread, -1) != 0) {
      mask |= EventHookBit(hook);
    }
    lua_pop(thread, 1);
  }
  return mask;
}

}  // namespace

Conversation* RunningConversation(lua_State* thread) {
  auto* conversation = static_cast<Conversation*>(lua_getthreaddata(thread));
  if (conversation == nullptr || conversation->thread != thread ||
      conversation->state != ConversationState::kRunning) {
    return nullptr;
  }
  return conversation;
}

ScriptEngineConfig ScriptEngineConfig::Default() {
  return {.memory_limit = server::kScriptVmMemoryLimit,
          .resume_budget = server::kScriptResumeBudget,
          .answer_timeout = server::kScriptAnswerTimeout};
}

ScriptEngine::ScriptEngine(std::shared_ptr<const ScriptSnapshot> snapshot,
                           const ScriptEngineConfig& config)
    : vm_(config.memory_limit, config.resume_budget),
      config_(config),
      snapshot_(std::move(snapshot)) {
  vm_.set_host(this);
  lua_State* state = vm_.state();
  lua_pushcfunction(
      state,
      [](lua_State* caller) {
        return ScriptEngine::From(caller).Require(caller);
      },
      "require");
  lua_setglobal(state, "require");
  vm_.Sandbox();
  lua_createtable(state, 0, 1);
  lua_pushvalue(state, LUA_GLOBALSINDEX);
  lua_rawsetfield(state, -2, "__index");
  lua_setreadonly(state, -1, 1);
  sandbox_metatable_ref_ = lua_ref(state, -1);
  lua_pop(state, 1);
  ResetModules();
}

ScriptEngine::~ScriptEngine() = default;

ScriptEngine& ScriptEngine::From(lua_State* state) {
  return *static_cast<ScriptEngine*>(ScriptVm::From(state).host());
}

void ScriptEngine::SetSnapshot(std::shared_ptr<const ScriptSnapshot> snapshot) {
  snapshot_ = std::move(snapshot);
  ResetChunks();
  ResetModules();
}

std::expected<ConversationHandle, StartError> ScriptEngine::Start(
    ConversationStart start) {
  ended_.reset();
  const CompiledScript* script =
      snapshot_->Find({.type = start.type, .name = start.name});
  if (script == nullptr) {
    return std::unexpected(StartError::kScriptNotFound);
  }
  Conversation& conversation = Acquire();
  const ConversationHandle handle{.index = conversation.index,
                                  .generation = conversation.generation};
  lua_State* state = vm_.state();
  const int main_top = lua_gettop(state);
  try {
    conversation.path.assign(script->path);
    AssignRetaining(conversation.owner, std::move(start.owner));
    conversation.sink = std::move(start.sink);
    conversation.user = start.user;
    const int global_count = static_cast<int>(start.npc.has_value()) +
                             static_cast<int>(start.user != nullptr) +
                             static_cast<int>(start.quest.has_value()) +
                             static_cast<int>(start.portal.has_value()) +
                             static_cast<int>(start.item.has_value()) +
                             static_cast<int>(start.reactor.has_value()) +
                             static_cast<int>(start.field.has_value());
    lua_State* thread = PrepareThread(conversation, global_count);
    if (start.npc) {
      PushObject(thread, Npc{.speaker = *start.npc});
      lua_rawsetfield(thread, 1, "npc");
    }
    if (start.user != nullptr) {
      PushObject(thread, User{.character_id = start.user->character_id()});
      lua_rawsetfield(thread, 1, "user");
    }
    SetEnvField(thread, "quest", start.quest);
    SetEnvField(thread, "portal", start.portal);
    SetEnvField(thread, "item", start.item);
    SetEnvField(thread, "reactor", start.reactor);
    SetEnvField(thread, "field", start.field);
    FinishThreadSandbox(thread);
    if (!PushChunk(thread, *script)) {
      Close(conversation, false);
      lua_gc(state, LUA_GCCOLLECT, 0);
      return std::unexpected(StartError::kLoadFailed);
    }
    Resume(conversation, 0);
  } catch (const std::exception& error) {
    Recover(handle, error, main_top);
    return std::unexpected(StartError::kLoadFailed);
  }
  return handle;
}

Conversation& ScriptEngine::Acquire() {
  if (vm_.memory_used() + kStartHeadroom > vm_.memory_limit()) {
    lua_gc(vm_.state(), LUA_GCCOLLECT, 0);
  }
  uint32_t index = 0;
  if (free_slots_.empty()) {
    index = static_cast<uint32_t>(conversations_.size());
    conversations_.emplace_back().index = index;
  } else {
    index = free_slots_.back();
    free_slots_.pop_back();
  }
  ++open_count_;
  Conversation& conversation = conversations_[index];
  conversation.state = ConversationState::kRunning;
  return conversation;
}

lua_State* ScriptEngine::PrepareThread(Conversation& conversation,
                                       const int expected_globals) {
  lua_State* thread = conversation.thread;
  if (thread == nullptr) {
    lua_State* state = vm_.state();
    thread = lua_newthread(state);
    conversation.thread = thread;
    conversation.thread_ref = lua_ref(state, -1);
    lua_pop(state, 1);
  }
  lua_setthreaddata(thread, &conversation);
  lua_createtable(thread, 0, expected_globals);
  return thread;
}

void ScriptEngine::FinishThreadSandbox(lua_State* thread) const {
  lua_getref(thread, sandbox_metatable_ref_);
  lua_setmetatable(thread, 1);
  lua_setsafeenv(thread, 1, 1);
  lua_replace(thread, LUA_GLOBALSINDEX);
}

bool ScriptEngine::RunToEnd(Conversation& conversation,
                            const int argument_count, const int result_count) {
  lua_State* thread = conversation.thread;
  vm_.BeginResume();
  const int status = lua_resume(thread, nullptr, argument_count);
  vm_.EndResume();
  if (status == LUA_OK) {
    if (lua_gettop(thread) < result_count) {
      util::LogWarn("[Script] {}: returned {} values, expected {} ({})",
                    conversation.path, lua_gettop(thread), result_count,
                    conversation.owner);
      return false;
    }
    return true;
  }
  if (status == LUA_YIELD) {
    util::LogWarn("[Script] {}: an event hook cannot wait ({})",
                  conversation.path, conversation.owner);
  } else {
    const char* error = lua_tostring(thread, -1);
    const std::string_view message = error != nullptr ? error : "unknown error";
    if (message.starts_with(conversation.path)) {
      util::LogWarn("[Script] {} ({})", message, conversation.owner);
    } else {
      util::LogWarn("[Script] {}: {} ({})", conversation.path, message,
                    conversation.owner);
    }
    if (status == LUA_ERRMEM) {
      lua_gc(vm_.state(), LUA_GCCOLLECT, 0);
    }
  }
  return false;
}

namespace {

std::optional<int32_t> OptionalIntField(lua_State* thread, const int table,
                                        const char* name) {
  lua_getfield(thread, table, name);
  std::optional<int32_t> value;
  if (lua_isnumber(thread, -1) != 0) {
    value = static_cast<int32_t>(lua_tointeger(thread, -1));
  }
  lua_pop(thread, 1);
  return value;
}

constexpr size_t kMaxEventFields = 16;

// Reads the event table's config, or the reason it is not one
std::optional<std::string> ReadEventConfig(
    lua_State* thread, const int table,
    game::field::FieldInstanceConfig& config) {
  if (lua_istable(thread, table) == 0) {
    return "an event script must return a table";
  }
  lua_getfield(thread, table, "fields");
  if (lua_istable(thread, -1) == 0) {
    lua_pop(thread, 1);
    return "the event table has no fields list";
  }
  const int count = lua_objlen(thread, -1);
  if (count <= 0 || std::cmp_greater(count, kMaxEventFields)) {
    lua_pop(thread, 1);
    return "fields must list 1 to 16 field ids";
  }
  for (int i = 1; i <= count; ++i) {
    lua_rawgeti(thread, -1, i);
    if (lua_isnumber(thread, -1) == 0) {
      lua_pop(thread, 2);
      return "fields must hold only field ids";
    }
    config.field_ids.push_back(static_cast<int32_t>(lua_tointeger(thread, -1)));
    lua_pop(thread, 1);
  }
  lua_pop(thread, 1);
  config.return_field = OptionalIntField(thread, table, "returnField");
  if (const std::optional<int32_t> portal =
          OptionalIntField(thread, table, "returnPortal")) {
    if (!std::in_range<uint8_t>(*portal)) {
      return "returnPortal is out of range";
    }
    config.return_portal = static_cast<uint8_t>(*portal);
  }
  if (const std::optional<int32_t> limit =
          OptionalIntField(thread, table, "timeLimit")) {
    if (*limit <= 0) {
      return "timeLimit must be above 0 seconds";
    }
    config.time_limit = std::chrono::seconds(*limit);
  }
  return std::nullopt;
}

}  // namespace

std::expected<EventScript, StartError> ScriptEngine::LoadEvent(
    const std::string_view name, std::string owner) {
  ended_.reset();
  const CompiledScript* script =
      snapshot_->Find({.type = ScriptType::kEvent, .name = name});
  if (script == nullptr) {
    return std::unexpected(StartError::kScriptNotFound);
  }
  Conversation& conversation = Acquire();
  const ConversationHandle handle{.index = conversation.index,
                                  .generation = conversation.generation};
  lua_State* state = vm_.state();
  const int main_top = lua_gettop(state);
  try {
    conversation.path.assign(script->path);
    AssignRetaining(conversation.owner, std::move(owner));
    lua_State* thread = PrepareThread(conversation, 0);
    FinishThreadSandbox(thread);
    if (!PushChunk(thread, *script) || !RunToEnd(conversation, 0, 1)) {
      Close(conversation);
      return std::unexpected(StartError::kLoadFailed);
    }
    EventScript event;
    event.path = script->path;
    event.config.name = std::string(name);
    const int table = lua_gettop(thread);
    if (const std::optional<std::string> error =
            ReadEventConfig(thread, table, event.config)) {
      util::LogWarn("[Script] {}: {} ({})", script->path, *error,
                    conversation.owner);
      Close(conversation);
      return std::unexpected(StartError::kLoadFailed);
    }
    event.hook_mask = ProbeEventHookMask(thread, table);
    event.hooks_ref = lua_ref(thread, -1);
    lua_newtable(thread);
    event.state_ref = lua_ref(thread, -1);
    Close(conversation);
    return event;
  } catch (const std::exception& error) {
    Recover(handle, error, main_top);
    return std::unexpected(StartError::kLoadFailed);
  }
}

bool ScriptEngine::CallEvent(const EventScript& script, const EventHook hook,
                             game::field::FieldInstance& instance,
                             user::User* user,
                             const std::span<const EventValue> args) {
  if (script.hooks_ref == LUA_NOREF ||
      (script.hook_mask & EventHookBit(hook)) == 0) {
    return true;
  }
  return CallEventImpl(script, EventHookName(hook), instance, user, args);
}

bool ScriptEngine::CallEvent(const EventScript& script,
                             const std::string_view hook,
                             game::field::FieldInstance& instance,
                             user::User* user,
                             const std::span<const EventValue> args) {
  if (script.hooks_ref == LUA_NOREF) {
    return true;
  }
  if (const std::optional<EventHook> known = ParseEventHook(hook)) {
    return CallEvent(script, *known, instance, user, args);
  }
  if (hook.size() < 64) {
    std::array<char, 64> hook_buf{};
    std::memcpy(hook_buf.data(), hook.data(), hook.size());
    hook_buf[hook.size()] = '\0';
    return CallEventImpl(script, hook_buf.data(), instance, user, args);
  }
  const std::string hook_copy(hook);
  return CallEventImpl(script, hook_copy.c_str(), instance, user, args);
}

bool ScriptEngine::CallEventImpl(const EventScript& script,
                                 const char* hook_name,
                                 game::field::FieldInstance& instance,
                                 user::User* user,
                                 const std::span<const EventValue> args) {
  ended_.reset();
  Conversation& conversation = Acquire();
  const ConversationHandle handle{.index = conversation.index,
                                  .generation = conversation.generation};
  lua_State* state = vm_.state();
  const int main_top = lua_gettop(state);
  try {
    conversation.path.assign(script.path);
    conversation.owner.clear();
    std::format_to(std::back_inserter(conversation.owner), "instance {} {}",
                   instance.id(), instance.name());
    conversation.user = user;
    conversation.instance = &instance;
    conversation.event_state_ref = script.state_ref;
    lua_State* thread = PrepareThread(conversation, 0);
    FinishThreadSandbox(thread);
    lua_getref(thread, script.hooks_ref);
    lua_getfield(thread, -1, hook_name);
    lua_remove(thread, -2);
    if (lua_isfunction(thread, -1) == 0) {
      Close(conversation);
      return true;
    }
    PushObject(thread, Instance{.instance_id = instance.id()});
    int argument_count = 1;
    if (user != nullptr) {
      PushObject(thread, User{.character_id = user->character_id()});
      ++argument_count;
    }
    for (const EventValue& value : args) {
      if (const int64_t* number = std::get_if<int64_t>(&value)) {
        lua_pushnumber(thread, static_cast<double>(*number));
      } else {
        const std::string_view text = std::get<std::string_view>(value);
        lua_pushlstring(thread, text.empty() ? "" : text.data(), text.size());
      }
      ++argument_count;
    }
    const bool ran = RunToEnd(conversation, argument_count, 0);
    Close(conversation);
    return ran;
  } catch (const std::exception& error) {
    Recover(handle, error, main_top);
    return false;
  }
}

void ScriptEngine::ReleaseEvent(EventScript& script) {
  lua_State* state = vm_.state();
  if (script.hooks_ref != LUA_NOREF) {
    lua_unref(state, script.hooks_ref);
    script.hooks_ref = LUA_NOREF;
  }
  if (script.state_ref != LUA_NOREF) {
    lua_unref(state, script.state_ref);
    script.state_ref = LUA_NOREF;
  }
  script.hook_mask = 0;
}

AnswerResult ScriptEngine::Answer(const ConversationHandle handle,
                                  net::InPacket& packet) {
  ended_.reset();
  Conversation* conversation = Find(handle);
  if (conversation == nullptr ||
      conversation->state != ConversationState::kAwaitingAnswer ||
      !conversation->pending) {
    return AnswerResult::kNoConversation;
  }
  std::expected<ScriptAnswer, AnswerReject> answer =
      ValidateAnswer(*conversation->pending, packet);
  if (!answer) {
    util::LogWarn("[Script] {}: rejected an answer, {} ({})",
                  conversation->path, AnswerRejectName(answer.error()),
                  conversation->owner);
    Close(*conversation);
    return AnswerResult::kRejected;
  }
  Conversation& open = *conversation;
  lua_State* thread = open.thread;
  const int main_top = lua_gettop(vm_.state());
  try {
    return std::visit(
        [&]<typename T>(T& value) -> AnswerResult {
          if constexpr (std::is_same_v<T, EndChat>) {
            Close(open);
            return AnswerResult::kEndChat;
          } else if constexpr (std::is_same_v<T, SayPrev> ||
                               std::is_same_v<T, SayNext>) {
            const bool forward = std::is_same_v<T, SayNext>;
            if (forward && open.page + 1 >= open.page_count) {
              open.pending.reset();
              Resume(open, 0);
              return AnswerResult::kAccepted;
            }
            if (forward) {
              ++open.page;
            } else if (open.page > 0) {
              --open.page;
            }
            const SayPage& page = open.pages[open.page];
            SendMessage(open, page.speaker, page.say);
            open.pending =
                Say{.text = {}, .prev = page.say.prev, .next = page.say.next};
            open.deadline =
                std::chrono::steady_clock::now() + config_.answer_timeout;
            return AnswerResult::kAccepted;
          } else {
            if constexpr (std::is_same_v<T, bool>) {
              lua_pushboolean(thread, value ? 1 : 0);
            } else if constexpr (std::is_same_v<T, int32_t>) {
              lua_pushinteger(thread, value);
            } else {
              lua_pushlstring(thread, value.data(), value.size());
            }
            open.pending.reset();
            Resume(open, 1);
            return AnswerResult::kAccepted;
          }
        },
        *answer);
  } catch (const std::exception& error) {
    Recover(handle, error, main_top);
    return AnswerResult::kRejected;
  }
}

void ScriptEngine::Cancel(const ConversationHandle handle) {
  if (Conversation* conversation = Find(handle)) {
    Close(*conversation);
  }
}

void ScriptEngine::Tick(const std::chrono::steady_clock::time_point now) {
  if (open_count_ == 0) {
    return;
  }
  for (Conversation& conversation : conversations_) {
    if (conversation.state == ConversationState::kAwaitingAnswer &&
        conversation.deadline < now) {
      util::LogInfo("[Script] {}: no answer in time ({})", conversation.path,
                    conversation.owner);
      Close(conversation);
    }
  }
}

bool ScriptEngine::IsOpen(const ConversationHandle handle) const {
  return handle.index < conversations_.size() &&
         conversations_[handle.index].generation == handle.generation &&
         conversations_[handle.index].state != ConversationState::kClosed;
}

int ScriptEngine::Ask(lua_State* thread, const ScriptSpeaker& speaker,
                      ScriptMessage message) {
  const Conversation* current = RunningConversation(thread);
  if (current == nullptr || current->index >= conversations_.size() ||
      &conversations_[current->index] != current) {
    luaL_error(thread, "dialogs can only be shown by the conversation itself");
  }
  if (current->instance != nullptr) {
    luaL_error(thread, "an event hook cannot show a dialog");
  }
  Conversation* conversation = &conversations_[current->index];
  const net::OutPacket packet =
      net::packets::script_man::ScriptMessage(speaker, message);
  if (packet.size() > net::kMaxPacketSize) {
    luaL_error(thread, "dialog is %d bytes, a packet holds at most %d",
               static_cast<int>(packet.size()),
               static_cast<int>(net::kMaxPacketSize));
  }
  if (const Say* say = std::get_if<Say>(&message)) {
    if (conversation->page_count < kMaxSayPages) {
      if (conversation->page_count == conversation->pages.size()) {
        conversation->pages.push_back({.speaker = speaker, .say = {}});
      }
      SayPage& slot = conversation->pages[conversation->page_count];
      slot.speaker = speaker;
      slot.say.text.assign(say->text);
      slot.say.prev = say->prev;
      slot.say.next = say->next;
      conversation->page = conversation->page_count++;
    } else {
      std::rotate(conversation->pages.begin(), conversation->pages.begin() + 1,
                  conversation->pages.begin() + kMaxSayPages);
      SayPage& slot = conversation->pages[kMaxSayPages - 1];
      slot.speaker = speaker;
      slot.say.text.assign(say->text);
      slot.say.prev = say->prev;
      slot.say.next = say->next;
      conversation->page = kMaxSayPages - 1;
    }
  } else {
    conversation->page_count = 0;
    conversation->page = 0;
  }
  if (conversation->sink) {
    conversation->sink(packet);
  }
  std::visit(
      [&](auto& value) {
        if (value.text.capacity() > conversation->dialog_scratch.capacity() &&
            value.text.capacity() <= kMaxRetainedDialogText) {
          conversation->dialog_scratch = std::move(value.text);
          conversation->dialog_scratch.clear();
        }
        value.text.clear();
      },
      message);
  conversation->pending = std::move(message);
  conversation->state = ConversationState::kAwaitingAnswer;
  conversation->deadline =
      std::chrono::steady_clock::now() + config_.answer_timeout;
  return lua_yield(thread, 0);
}

std::optional<EndAction> ScriptEngine::TakeEndAction(
    const ConversationHandle handle) {
  if (!ended_ || ended_->first != handle) {
    return std::nullopt;
  }
  std::optional<EndAction> action = std::move(ended_->second);
  ended_.reset();
  return action;
}

int ScriptEngine::End(lua_State* thread, EndAction action) {
  Conversation* conversation = RunningConversation(thread);
  if (conversation == nullptr || conversation->index >= conversations_.size() ||
      &conversations_[conversation->index] != conversation) {
    luaL_error(thread, "only the conversation itself can end it");
  }
  if (conversation->instance != nullptr) {
    luaL_error(thread, "an event hook warps with instance:warp");
  }
  conversation->end_action = std::move(action);
  conversation->state = ConversationState::kEnding;
  return lua_yield(thread, 0);
}

int ScriptEngine::Require(lua_State* state) {
  const char* name = luaL_checkstring(state, 1);
  const CompiledScript* module = snapshot_->FindModule(name);
  if (module == nullptr) {
    luaL_error(state, "module '%s' not found", name);
  }
  lua_getref(state, modules_ref_);
  lua_getfield(state, -1, name);
  if (lua_islightuserdata(state, -1)) {
    luaL_error(state, "require cycle through '%s'", name);
  }
  if (!lua_isnil(state, -1)) {
    return 1;
  }
  lua_pop(state, 1);
  lua_pushlightuserdata(state, &modules_ref_);
  lua_setfield(state, -2, name);
  lua_State* module_thread = lua_newthread(state);
  luaL_sandboxthread(module_thread);
  const int loaded =
      luau_load(module_thread, module->chunk_name.c_str(),
                module->bytecode.data(), module->bytecode.size(), 0);
  if (loaded != 0 || lua_pcall(module_thread, 0, 1, 0) != LUA_OK) {
    lua_pushnil(state);
    lua_setfield(state, -3, name);
    lua_xmove(module_thread, state, 1);
    lua_error(state);
  }
  if (lua_istable(module_thread, -1)) {
    lua_setreadonly(module_thread, -1, 1);
  }
  lua_xmove(module_thread, state, 1);
  lua_pushvalue(state, -1);
  lua_setfield(state, -4, name);
  return 1;
}

Conversation* ScriptEngine::Find(const ConversationHandle handle) {
  if (!IsOpen(handle)) {
    return nullptr;
  }
  return &conversations_[handle.index];
}

bool ScriptEngine::PushChunk(lua_State* thread, const CompiledScript& script) {
  lua_State* state = vm_.state();
  const std::span<const CompiledScript> scripts = snapshot_->scripts;
  size_t id = script.id;
  if (id >= scripts.size() || &scripts[id] != &script) {
    id = static_cast<size_t>(&script - scripts.data());
  }
  if (id >= chunks_.size()) {
    chunks_.resize(std::max(scripts.size(), id + 1));
  }
  LoadedChunk& chunk = chunks_[id];
  if (chunk.ref == LUA_NOREF || chunk.version != script.version) {
    if (chunk.ref != LUA_NOREF) {
      lua_unref(state, chunk.ref);
      chunk.ref = LUA_NOREF;
    }
    if (luau_load(state, script.chunk_name.c_str(), script.bytecode.data(),
                  script.bytecode.size(), 0) != 0) {
      util::LogError("[Script] {}: {}", script.path, lua_tostring(state, -1));
      lua_pop(state, 1);
      return false;
    }
    chunk.ref = lua_ref(state, -1);
    chunk.version = script.version;
    lua_pop(state, 1);
  }
  lua_getref(thread, chunk.ref);
  lua_clonefunction(thread, -1);
  lua_remove(thread, -2);
  return true;
}

void ScriptEngine::Resume(Conversation& conversation,
                          const int argument_count) {
  lua_State* thread = conversation.thread;
  conversation.state = ConversationState::kRunning;
  vm_.BeginResume();
  const int status = lua_resume(thread, nullptr, argument_count);
  vm_.EndResume();
  if (status == LUA_YIELD &&
      conversation.state == ConversationState::kAwaitingAnswer) {
    return;
  }
  if (status == LUA_YIELD && conversation.end_action) {
    ended_.emplace(ConversationHandle{.index = conversation.index,
                                      .generation = conversation.generation},
                   std::move(*conversation.end_action));
  } else if (status == LUA_YIELD) {
    util::LogWarn("[Script] {}: yielded outside a dialog ({})",
                  conversation.path, conversation.owner);
  } else if (status != LUA_OK) {
    const char* error = lua_tostring(thread, -1);
    const std::string_view message = error != nullptr ? error : "unknown error";
    if (message.starts_with(conversation.path)) {
      util::LogWarn("[Script] {} ({})", message, conversation.owner);
    } else {
      util::LogWarn("[Script] {}: {} ({})", conversation.path, message,
                    conversation.owner);
    }
  }
  Close(conversation, status != LUA_ERRMEM);
  if (status == LUA_ERRMEM) {
    lua_gc(vm_.state(), LUA_GCCOLLECT, 0);
  }
}

void ScriptEngine::Close(Conversation& conversation, const bool allow_recycle) {
  lua_State* main_state = vm_.state();
  lua_State* reused_thread = nullptr;
  int reused_ref = LUA_NOREF;
  if (conversation.thread != nullptr) {
    lua_setthreaddata(conversation.thread, nullptr);
    const int costatus =
        conversation.thread_ref != LUA_NOREF
            ? lua_costatus(main_state, conversation.thread)
            : LUA_CORUN;
    if (allow_recycle && conversation.index < kMaxPooledThreads &&
        (costatus == LUA_COFIN || costatus == LUA_COSUS ||
         costatus == LUA_COERR) &&
        vm_.memory_used() + kStartHeadroom <= vm_.memory_limit()) {
      lua_resetthread(conversation.thread);
      lua_pushvalue(main_state, LUA_GLOBALSINDEX);
      lua_xmove(main_state, conversation.thread, 1);
      lua_replace(conversation.thread, LUA_GLOBALSINDEX);
      reused_thread = conversation.thread;
      reused_ref = conversation.thread_ref;
      conversation.thread = nullptr;
      conversation.thread_ref = LUA_NOREF;
    }
  }
  if (conversation.thread_ref != LUA_NOREF) {
    lua_unref(main_state, conversation.thread_ref);
  }
  ++conversation.generation;
  conversation.Reset();
  conversation.thread = reused_thread;
  conversation.thread_ref = reused_ref;
  free_slots_.push_back(conversation.index);
  --open_count_;
}

// Logs before closing because a Luau error message lives on the thread's stack
void ScriptEngine::Recover(const ConversationHandle handle,
                           const std::exception& error, const int main_top) {
  if (Conversation* conversation = Find(handle)) {
    util::LogError("[Script] {}: {} ({})", conversation->path, error.what(),
                   conversation->owner);
    Close(*conversation, false);
  } else {
    util::LogError("[Script] {}", error.what());
  }
  lua_settop(vm_.state(), main_top);
  lua_gc(vm_.state(), LUA_GCCOLLECT, 0);
}

void ScriptEngine::ResetChunks() {
  for (const LoadedChunk& chunk : chunks_) {
    if (chunk.ref != LUA_NOREF) {
      lua_unref(vm_.state(), chunk.ref);
    }
  }
  chunks_.clear();
}

void ScriptEngine::ResetModules() {
  lua_State* state = vm_.state();
  if (modules_ref_ != LUA_NOREF) {
    lua_unref(state, modules_ref_);
    modules_ref_ = LUA_NOREF;
  }
  lua_newtable(state);
  modules_ref_ = lua_ref(state, -1);
  lua_pop(state, 1);
}

}  // namespace lonems::script
