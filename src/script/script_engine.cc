#include "script/script_engine.h"

#include <lua.h>
#include <lualib.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "game/boss/boss_entry.h"
#include "game/constants/boss/boss_constants.h"
#include "game/constants/boss/boss_entry_constants.h"
#include "game/constants/instance/shared_room_constants.h"
#include "game/constants/instance/squad_constants.h"
#include "game/field/field_config.h"
#include "game/field/field_instance.h"
#include "game/field/instance_lives.h"
#include "net/packet.h"
#include "net/packets/script/script_man_packet.h"
#include "script/binding/binding.h"
#include "script/binding/instance.h"
#include "script/binding/npc.h"
#include "script/binding/user.h"
#include "script/compiled_script.h"
#include "script/conversation.h"
#include "script/party_quest_config.h"
#include "script/script_library.h"
#include "script/script_message.h"
#include "server/server_config.h"
#include "user/user.h"
#include "util/log.h"
#include "util/scope_exit.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/reactor_info.h"
#include "wz/skill_info.h"

namespace lonems::script {

namespace {

constexpr std::string_view kPartyQuestKey = "partyQuest";
constexpr std::string_view kEventMobScalingKey = "mobScaling";
constexpr std::string_view kEventMobScalingByCreator = "leader";
constexpr std::string_view kGrantSkillsKey = "grantSkills";
constexpr std::string_view kGrantSkillsQuestKey = "grantSkillsQuest";
constexpr std::string_view kSquadKey = "squad";
constexpr std::string_view kEventTimeLimitFromField = "field";
// Bytes of an event hook's string result that are kept
constexpr size_t kMaxEventResultLength = 32;

constexpr size_t kMaxSayPages = 32;
constexpr size_t kMaxEventThreadPool = 8;
constexpr size_t kStartHeadroom = size_t{64} << 10U;
constexpr size_t kMaxEventEncounterParams = 64;
constexpr size_t kMaxEventEncounterParamKeyLength = 32;
constexpr double kMaxEventEncounterParamMagnitude = 9007199254740992.0;
constexpr std::string_view kEventLivesRemainLife = "remainLife";
constexpr std::string_view kEventLivesDeathCountInfo = "deathCountInfo";
constexpr std::string_view kEventLivesNone = "none";
constexpr std::string_view kEventLivesRespawnRoom = "room";
constexpr std::string_view kEventLivesPoolShared = "shared";
constexpr std::string_view kEventLivesPoolPerMember = "perMember";
constexpr std::string_view kEventLivesCountFromField = "field";
constexpr int32_t kMaxEventEntryItemCount = 100;

void SendMessage(Conversation& conversation, const ScriptSpeaker& speaker,
                 const ScriptMessage& message) {
  if (conversation.sink) {
    conversation.sink(
        net::packets::script_man::ScriptMessage(speaker, message));
  }
}

constexpr std::array<std::string_view, kEventHookCount> kEventHookNames = {
    "onStart",          "onEnter",        "onLeave",
    "onMobDie",         kEventEscortHook, kEventItemDropHook,
    kEventPickUpHook,   "onTimer",        "onEnd",
    "onStageEnter",     "onStageClear",   "onReactorHit",
    "onReactorDestroy", "onSignal",       "onFail",
    "exitCheck",        "onEncounterEnd", "onDefenseEnd",
    kEventLivesGoneHook, "onBanMap",       "onShooter"};

std::optional<EventHook> FindKnownEventHook(const std::string_view name) {
  for (size_t i = 0; i < kEventHookNames.size(); ++i) {
    if (kEventHookNames[i] == name) {
      return static_cast<EventHook>(i);
    }
  }
  return std::nullopt;
}

std::string FormatConversationOwner(const Conversation& conversation) {
  if (!conversation.owner.empty()) {
    return conversation.owner;
  }
  if (conversation.instance != nullptr) {
    return std::format("instance {} {}", conversation.instance->id(),
                       conversation.instance->name());
  }
  return {};
}

template <ScriptObject T>
void SetGlobal(lua_State* thread, const char* name,
               const std::optional<T>& value) {
  if (value) {
    PushObject(thread, *value);
    lua_setglobal(thread, name);
  }
}

}  // namespace

Conversation* RunningConversation(lua_State* thread) {
  auto* conversation = static_cast<Conversation*>(lua_getthreaddata(thread));
  if (conversation == nullptr || conversation->thread != thread ||
      !conversation->running()) {
    return nullptr;
  }
  return conversation;
}

ScriptEngineConfig ScriptEngineConfig::Default() {
  return {.memory_limit = server::kScriptVmMemoryLimit,
          .resume_budget = server::kScriptResumeBudget,
          .direction_answer_timeout = server::kScriptDirectionAnswerTimeout};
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
  ResetModules();
  LoadPartyQuests();
}

ScriptEngine::~ScriptEngine() { ClearEventThreadPool(); }

ScriptEngine& ScriptEngine::From(lua_State* state) {
  return *static_cast<ScriptEngine*>(ScriptVm::From(state).host());
}

void ScriptEngine::SetSnapshot(std::shared_ptr<const ScriptSnapshot> snapshot) {
  snapshot_ = std::move(snapshot);
  ResetChunks();
  ResetModules();
  LoadPartyQuests();
}

void ScriptEngine::LoadPartyQuests() {
  party_quests_.clear();
  broken_party_quests_.clear();
  instance_granted_skills_.clear();
  squad_events_.clear();
  const util::ScopedFlag loading(loading_party_quests_);
  for (const CompiledScript& script : snapshot_->scripts) {
    if (script.type != ScriptType::kEvent ||
        (!script.bytecode.contains(kPartyQuestKey) &&
         !script.bytecode.contains(kGrantSkillsKey) &&
         !script.bytecode.contains(kSquadKey))) {
      continue;
    }
    std::expected<EventScript, StartError> loaded =
        LoadEvent(script.name, "party quest check");
    if (!loaded) {
      continue;
    }
    if (loaded->config.party_quest != nullptr) {
      party_quests_.push_back(loaded->config.party_quest);
    }
    if (std::ranges::any_of(
            loaded->config.grant_skills,
            [](const int32_t skill_id) { return skill_id != 0; })) {
      instance_granted_skills_.push_back(game::field::InstanceGrantSkillSet{
          .skills = loaded->config.grant_skills,
          .learned_with_quest = loaded->config.grant_skills_quest});
    }
    if (loaded->config.squad) {
      squad_events_.push_back(
          SquadEvent{.name = loaded->config.name,
                     .squad = *loaded->config.squad,
                     .boss_entry = loaded->config.boss_entry});
    }
    ReleaseEvent(*loaded);
  }
}

const SquadEvent* ScriptEngine::FindSquadEvent(
    const std::string_view name) const {
  const auto found = std::ranges::find(squad_events_, name, &SquadEvent::name);
  return found != squad_events_.end() ? &*found : nullptr;
}

std::shared_ptr<const game::field::PartyQuestDefinition>
ScriptEngine::FindPartyQuest(const std::string_view name) const {
  for (const std::shared_ptr<const game::field::PartyQuestDefinition>&
           definition : party_quests_) {
    if (definition->name == name) {
      return definition;
    }
  }
  return nullptr;
}

bool ScriptEngine::IsBrokenPartyQuest(const std::string_view name) const {
  return std::ranges::contains(broken_party_quests_, name);
}

std::optional<std::string> ScriptEngine::ReadEventPartyQuest(
    lua_State* thread, const int table,
    game::field::FieldInstanceConfig& config) {
  lua_getfield(thread, table, std::string(kPartyQuestKey).c_str());
  const bool declared = !lua_isnil(thread, -1);
  lua_pop(thread, 1);
  if (!declared) {
    return std::nullopt;
  }
  if (!loading_party_quests_) {
    config.party_quest = FindPartyQuest(config.name);
    if (config.party_quest == nullptr) {
      return "its partyQuest failed the checks when the scripts loaded";
    }
    return std::nullopt;
  }
  auto definition = std::make_shared<game::field::PartyQuestDefinition>();
  if (std::optional<std::string> error =
          ReadPartyQuestConfig(thread, table, config, *definition)) {
    broken_party_quests_.push_back(config.name);
    return std::format("partyQuest: {}", *error);
  }
  config.party_quest = std::move(definition);
  return std::nullopt;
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
    conversation.path = script->path;
    conversation.owner = std::move(start.owner);
    conversation.sink = std::move(start.sink);
    conversation.on_close = std::move(start.on_close);
    conversation.direction_scene = start.direction_scene;
    conversation.field_entry = start.type == ScriptType::kField;
    conversation.source_portal = start.portal ? start.portal->portal : nullptr;
    conversation.user = start.user;
    lua_State* thread = lua_newthread(state);
    conversation.thread = thread;
    conversation.thread_ref = lua_ref(state, -1);
    lua_pop(state, 1);
    luaL_sandboxthread(thread);
    lua_setthreaddata(thread, &conversation);
    if (start.npc) {
      PushObject(thread, Npc{.speaker = *start.npc});
      lua_setglobal(thread, "npc");
    }
    if (start.user != nullptr) {
      PushObject(thread, User{.character_id = start.user->character_id()});
      lua_setglobal(thread, "user");
    }
    SetGlobal(thread, "quest", start.quest);
    SetGlobal(thread, "portal", start.portal);
    SetGlobal(thread, "item", start.item);
    SetGlobal(thread, "reactor", start.reactor);
    SetGlobal(thread, "field", start.field);
    if (!PushChunk(thread, *script)) {
      Close(conversation, true);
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
  conversation.phase = Conversation::Running{};
  return conversation;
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
                    FormatConversationOwner(conversation));
      return false;
    }
    return true;
  }
  if (status == LUA_YIELD) {
    util::LogWarn("[Script] {}: an event hook cannot wait ({})",
                  conversation.path, FormatConversationOwner(conversation));
  } else {
    const char* error = lua_tostring(thread, -1);
    const std::string_view message = error != nullptr ? error : "unknown error";
    const std::string owner = FormatConversationOwner(conversation);
    if (message.starts_with(conversation.path)) {
      util::LogWarn("[Script] {} ({})", message, owner);
    } else {
      util::LogWarn("[Script] {}: {} ({})", conversation.path, message, owner);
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

std::optional<std::string> ReadEventBossEntry(
    lua_State* thread, const int table,
    game::field::FieldInstanceConfig& config) {
  lua_getfield(thread, table, "bossEntry");
  const int type = lua_type(thread, -1);
  if (type == LUA_TNIL) {
    lua_pop(thread, 1);
    return std::nullopt;
  }
  if (type != LUA_TSTRING) {
    lua_pop(thread, 1);
    return "bossEntry must be a group key string";
  }
  size_t length = 0;
  const char* text = lua_tolstring(thread, -1, &length);
  if (text == nullptr || length == 0 ||
      length > game::constants::kMaxBossEntryGroupKeyLength) {
    lua_pop(thread, 1);
    return "bossEntry is not a valid group key";
  }
  config.boss_entry =
      game::boss::BossEntryInfo::Get().Find(std::string_view(text, length));
  lua_pop(thread, 1);
  if (config.boss_entry == nullptr) {
    return "bossEntry names no group in data/timed_entries/boss_entry.toml";
  }
  return std::nullopt;
}

std::optional<std::string> ReadEventLivesFields(
    lua_State* thread, const int lives_table,
    const game::field::FieldInstanceConfig& config,
    game::field::InstanceLivesConfig& lives) {
  lua_getfield(thread, lives_table, "fields");
  if (lua_istable(thread, -1) == 0) {
    lua_pop(thread, 1);
    return "lives.fields must list the lives fields";
  }
  const int count = lua_objlen(thread, -1);
  if (count <= 0 || static_cast<size_t>(count) > config.field_ids.size()) {
    lua_pop(thread, 1);
    return "lives.fields must list 1 to all of the event's fields";
  }
  lives.field_ids.reserve(static_cast<size_t>(count));
  for (int i = 1; i <= count; ++i) {
    lua_rawgeti(thread, -1, i);
    if (lua_isnumber(thread, -1) == 0) {
      lua_pop(thread, 2);
      return "lives.fields must hold only field ids";
    }
    const auto field_id = static_cast<int32_t>(lua_tointeger(thread, -1));
    lua_pop(thread, 1);
    if (!std::ranges::contains(config.field_ids, field_id)) {
      lua_pop(thread, 1);
      return std::format("lives field {} is not in the event's fields",
                         field_id);
    }
    if (std::ranges::contains(lives.field_ids, field_id)) {
      lua_pop(thread, 1);
      return std::format("lives field {} is listed twice", field_id);
    }
    lives.field_ids.push_back(field_id);
  }
  lua_pop(thread, 1);
  return std::nullopt;
}

std::optional<std::string> CheckRemainLifeFields(
    const game::field::InstanceLivesConfig& lives) {
  bool shows_remain_life = false;
  for (const int32_t field_id : lives.field_ids) {
    const wz::FieldTemplate* field = wz::FieldInfo::Get().GetField(field_id);
    if (field == nullptr) {
      return std::format("lives field {} is not in Map.wz", field_id);
    }
    const int32_t field_type = field->field_type();
    if (!std::ranges::contains(game::constants::kRemainLifeFieldTypes,
                               field_type)) {
      continue;
    }
    if (field_type == game::constants::kRemainLifeType45FieldType &&
        field_id != game::constants::kRemainLifeType45Field) {
      return std::format(
          "lives field {} is fieldType 45, where only {} shows remainLife",
          field_id, game::constants::kRemainLifeType45Field);
    }
    shows_remain_life = true;
  }
  if (!shows_remain_life) {
    return std::string(
        "no lives field has fieldType 45, 51 or 96, so none shows remainLife");
  }
  return std::nullopt;
}

std::optional<std::string> ReadEventLivesDisplay(
    lua_State* thread, const int lives_table,
    game::field::InstanceLivesConfig& lives) {
  lua_getfield(thread, lives_table, "display");
  size_t length = 0;
  const char* text = lua_type(thread, -1) == LUA_TSTRING
                         ? lua_tolstring(thread, -1, &length)
                         : nullptr;
  const std::string_view display =
      text != nullptr ? std::string_view(text, length) : std::string_view();
  lua_pop(thread, 1);
  if (display == kEventLivesRemainLife) {
    lives.display = game::field::LivesDisplay::kRemainLife;
    return CheckRemainLifeFields(lives);
  }
  if (display == kEventLivesDeathCountInfo) {
    lives.display = game::field::LivesDisplay::kDeathCountInfo;
    return std::nullopt;
  }
  if (display == kEventLivesNone) {
    lives.display = game::field::LivesDisplay::kNone;
    return std::nullopt;
  }
  return "lives.display must be remainLife, deathCountInfo or none";
}

std::optional<std::string> ReadEventLivesRespawn(
    lua_State* thread, const int lives_table,
    game::field::InstanceLivesConfig& lives) {
  lua_getfield(thread, lives_table, "respawn");
  const int type = lua_type(thread, -1);
  size_t length = 0;
  const char* text =
      type == LUA_TSTRING ? lua_tolstring(thread, -1, &length) : nullptr;
  const std::string_view respawn =
      text != nullptr ? std::string_view(text, length) : std::string_view();
  lua_pop(thread, 1);
  if (type == LUA_TNIL) {
    return std::nullopt;
  }
  if (respawn == kEventLivesRespawnRoom) {
    lives.respawn_in_room = true;
    return std::nullopt;
  }
  return "lives.respawn must be room or absent";
}

std::optional<std::string> ReadEventLivesPool(
    lua_State* thread, const int lives_table,
    game::field::InstanceLivesConfig& lives) {
  lua_getfield(thread, lives_table, "pool");
  const int type = lua_type(thread, -1);
  size_t length = 0;
  const char* text =
      type == LUA_TSTRING ? lua_tolstring(thread, -1, &length) : nullptr;
  const std::string_view pool =
      text != nullptr ? std::string_view(text, length) : std::string_view();
  lua_pop(thread, 1);
  if (type == LUA_TNIL || pool == kEventLivesPoolPerMember) {
    lives.pool = game::field::LivesPool::kPerMember;
    return std::nullopt;
  }
  if (pool == kEventLivesPoolShared) {
    lives.pool = game::field::LivesPool::kShared;
    return std::nullopt;
  }
  return "lives.pool must be shared, perMember or absent";
}

std::optional<std::string> ReadEventLivesCount(
    lua_State* thread, const int lives_table,
    game::field::InstanceLivesConfig& lives) {
  lua_getfield(thread, lives_table, "count");
  if (lua_type(thread, -1) == LUA_TSTRING) {
    size_t length = 0;
    const char* text = lua_tolstring(thread, -1, &length);
    const bool from_field = text != nullptr && std::string_view(text, length) ==
                                                   kEventLivesCountFromField;
    lua_pop(thread, 1);
    if (!from_field) {
      return std::format("lives.count must be 1 to {} or field",
                         game::constants::kMaxDeathCountInfoValue);
    }
    lives.count_from_field = true;
    return std::nullopt;
  }
  lua_pop(thread, 1);
  const std::optional<int32_t> count =
      OptionalIntField(thread, lives_table, "count");
  if (!count || *count < 1 ||
      *count > game::constants::kMaxDeathCountInfoValue) {
    return std::format("lives.count must be 1 to {} or field",
                       game::constants::kMaxDeathCountInfoValue);
  }
  lives.count = *count;
  return std::nullopt;
}

std::optional<std::string> ResolveLivesCountFromFields(
    game::field::InstanceLivesConfig& lives) {
  if (!lives.count_from_field) {
    return std::nullopt;
  }
  int32_t count = 0;
  for (const int32_t field_id : lives.field_ids) {
    const wz::FieldTemplate* field = wz::FieldInfo::Get().GetField(field_id);
    if (field == nullptr) {
      return std::format("lives field {} is not in Map.wz", field_id);
    }
    const int32_t death_count = field->death_count() != 0
                                    ? field->death_count()
                                    : field->max_death_count();
    if (death_count == 0) {
      continue;
    }
    if (death_count < 1 ||
        death_count > game::constants::kMaxDeathCountInfoValue) {
      return std::format(
          "lives field {} has a death count of {}, lives.count = field needs "
          "1 to {}",
          field_id, death_count, game::constants::kMaxDeathCountInfoValue);
    }
    if (count != 0 && death_count != count) {
      return std::format(
          "lives field {} has a death count of {}, another lives field has {}",
          field_id, death_count, count);
    }
    count = death_count;
  }
  if (count == 0) {
    return std::string(
        "no lives field has a deathCount or maxDeathCount, lives.count = "
        "field needs one");
  }
  lives.count = count;
  return std::nullopt;
}

std::optional<std::string> ReadEventLives(
    lua_State* thread, const int table,
    game::field::FieldInstanceConfig& config) {
  lua_getfield(thread, table, "lives");
  const int type = lua_type(thread, -1);
  if (type == LUA_TNIL) {
    lua_pop(thread, 1);
    return std::nullopt;
  }
  if (type != LUA_TTABLE) {
    lua_pop(thread, 1);
    return "lives must be a table";
  }
  const int lives_table = lua_gettop(thread);
  game::field::InstanceLivesConfig lives;
  std::optional<std::string> error =
      ReadEventLivesCount(thread, lives_table, lives);
  if (!error) {
    error = ReadEventLivesFields(thread, lives_table, config, lives);
  }
  if (!error) {
    error = ResolveLivesCountFromFields(lives);
  }
  if (!error) {
    error = ReadEventLivesPool(thread, lives_table, lives);
  }
  if (!error) {
    error = ReadEventLivesDisplay(thread, lives_table, lives);
  }
  if (!error) {
    error = ReadEventLivesRespawn(thread, lives_table, lives);
  }
  lua_pop(thread, 1);
  if (error) {
    return error;
  }
  config.lives = std::move(lives);
  return std::nullopt;
}

std::optional<std::string> ReadEventEncounterParam(
    lua_State* thread, game::field::FieldInstanceConfig& config) {
  if (lua_type(thread, -2) != LUA_TSTRING) {
    return "encounter keys must be strings";
  }
  size_t length = 0;
  const char* key = lua_tolstring(thread, -2, &length);
  if (key == nullptr || length == 0 ||
      length > kMaxEventEncounterParamKeyLength) {
    return std::format("encounter keys must hold 1 to {} characters",
                       kMaxEventEncounterParamKeyLength);
  }
  const std::string_view name(key, length);
  if (lua_type(thread, -1) != LUA_TNUMBER) {
    return std::format("encounter.{} must be an integer", name);
  }
  const double value = lua_tonumber(thread, -1);
  if (!std::isfinite(value) || value != std::trunc(value) ||
      std::fabs(value) > kMaxEventEncounterParamMagnitude) {
    return std::format("encounter.{} must be an integer", name);
  }
  if (config.encounter_params.size() == kMaxEventEncounterParams) {
    return std::format("encounter holds more than {} values",
                       kMaxEventEncounterParams);
  }
  config.encounter_params.emplace_back(std::string(name),
                                       static_cast<int64_t>(value));
  return std::nullopt;
}

std::optional<std::string> ReadEventEncounter(
    lua_State* thread, const int table,
    game::field::FieldInstanceConfig& config) {
  lua_getfield(thread, table, "encounter");
  const int type = lua_type(thread, -1);
  if (type == LUA_TNIL) {
    lua_pop(thread, 1);
    return std::nullopt;
  }
  if (type != LUA_TTABLE) {
    lua_pop(thread, 1);
    return "encounter must be a table of integers";
  }
  const int encounter_table = lua_gettop(thread);
  lua_pushnil(thread);
  while (lua_next(thread, encounter_table) != 0) {
    if (std::optional<std::string> error =
            ReadEventEncounterParam(thread, config)) {
      lua_settop(thread, encounter_table - 1);
      config.encounter_params.clear();
      return error;
    }
    lua_pop(thread, 1);
  }
  lua_pop(thread, 1);
  std::ranges::sort(config.encounter_params, {},
                    &std::pair<std::string, int64_t>::first);
  return std::nullopt;
}

std::optional<std::string> ReadEventEntryItem(
    lua_State* thread, const int table,
    game::field::FieldInstanceConfig& config) {
  lua_getfield(thread, table, "entryItem");
  const int type = lua_type(thread, -1);
  if (type == LUA_TNIL) {
    lua_pop(thread, 1);
    return std::nullopt;
  }
  if (type != LUA_TTABLE) {
    lua_pop(thread, 1);
    return "entryItem must be a table of item and count";
  }
  const int entry_table = lua_gettop(thread);
  const std::optional<int32_t> item_id =
      OptionalIntField(thread, entry_table, "item");
  const std::optional<int32_t> count =
      OptionalIntField(thread, entry_table, "count");
  lua_pop(thread, 1);
  if (!item_id || wz::ItemInfo::Get().GetItem(*item_id) == nullptr) {
    return "entryItem.item must be an item id in Item.wz";
  }
  if (!count || *count < 1 || *count > kMaxEventEntryItemCount) {
    return std::format("entryItem.count must be 1 to {}",
                       kMaxEventEntryItemCount);
  }
  config.entry_item =
      game::field::InstanceEntryItem{.item_id = *item_id, .count = *count};
  return std::nullopt;
}

std::optional<int32_t> EventDeathReturnFieldAt(
    lua_State* thread, const int index,
    const game::field::FieldInstanceConfig& config) {
  if (lua_type(thread, index) != LUA_TNUMBER) {
    return std::nullopt;
  }
  const double value = lua_tonumber(thread, index);
  if (!std::isfinite(value) || value != std::trunc(value) ||
      value < std::numeric_limits<int32_t>::min() ||
      value > std::numeric_limits<int32_t>::max()) {
    return std::nullopt;
  }
  const auto field_id = static_cast<int32_t>(value);
  if (!std::ranges::contains(config.field_ids, field_id)) {
    return std::nullopt;
  }
  return field_id;
}

std::optional<std::string> ReadEventDeathReturn(
    lua_State* thread, game::field::FieldInstanceConfig& config) {
  const std::optional<int32_t> field_id =
      EventDeathReturnFieldAt(thread, -2, config);
  if (!field_id) {
    return "deathReturns keys must be field ids in the event's fields";
  }
  const std::optional<int32_t> return_field_id =
      EventDeathReturnFieldAt(thread, -1, config);
  if (!return_field_id) {
    return std::format(
        "deathReturns[{}] must be a field id in the event's fields", *field_id);
  }
  if (config.death_returns.size() == game::constants::kMaxDeathReturns) {
    return std::format("deathReturns holds more than {} pairs",
                       game::constants::kMaxDeathReturns);
  }
  config.death_returns.push_back(game::field::InstanceDeathReturn{
      .field_id = *field_id, .return_field_id = *return_field_id});
  return std::nullopt;
}

std::optional<std::string> ReadEventDeathReturns(
    lua_State* thread, const int table,
    game::field::FieldInstanceConfig& config) {
  lua_getfield(thread, table, "deathReturns");
  const int type = lua_type(thread, -1);
  if (type == LUA_TNIL) {
    lua_pop(thread, 1);
    return std::nullopt;
  }
  if (type != LUA_TTABLE) {
    lua_pop(thread, 1);
    return "deathReturns must map field ids to return field ids";
  }
  const int death_returns_table = lua_gettop(thread);
  lua_pushnil(thread);
  while (lua_next(thread, death_returns_table) != 0) {
    if (std::optional<std::string> error =
            ReadEventDeathReturn(thread, config)) {
      lua_settop(thread, death_returns_table - 1);
      config.death_returns.clear();
      return error;
    }
    lua_pop(thread, 1);
  }
  lua_pop(thread, 1);
  std::ranges::sort(config.death_returns, {},
                    &game::field::InstanceDeathReturn::field_id);
  return std::nullopt;
}

std::optional<std::string> ReadEventFieldSubset(
    lua_State* thread, const int table, const char* key,
    const game::field::FieldInstanceConfig& config,
    std::vector<int32_t>& subset) {
  lua_getfield(thread, table, key);
  const int type = lua_type(thread, -1);
  if (type == LUA_TNIL) {
    lua_pop(thread, 1);
    return std::nullopt;
  }
  const int count = type == LUA_TTABLE ? lua_objlen(thread, -1) : 0;
  if (count <= 0 || std::cmp_greater(count, config.field_ids.size())) {
    lua_pop(thread, 1);
    return std::format("{} must be a non-empty list of the event's fields",
                       key);
  }
  subset.reserve(static_cast<size_t>(count));
  for (int index = 1; index <= count; ++index) {
    lua_rawgeti(thread, -1, index);
    const std::optional<int32_t> field_id =
        EventDeathReturnFieldAt(thread, -1, config);
    lua_pop(thread, 1);
    if (!field_id || std::ranges::contains(subset, *field_id)) {
      lua_pop(thread, 1);
      subset.clear();
      return std::format(
          "{} must list distinct field ids in the event's fields", key);
    }
    subset.push_back(*field_id);
  }
  lua_pop(thread, 1);
  return std::nullopt;
}

std::optional<std::string> ReadEventDrainFields(
    lua_State* thread, const int table,
    game::field::FieldInstanceConfig& config) {
  if (std::optional<std::string> error = ReadEventFieldSubset(
          thread, table, "drainFields", config, config.drain_fields)) {
    return error;
  }
  return ReadEventFieldSubset(thread, table, "nonLethalDrainFields", config,
                              config.non_lethal_drain_fields);
}

std::optional<std::string> ReadEventClearDisease(
    lua_State* thread, game::field::FieldInstanceConfig& config) {
  if (lua_type(thread, -1) != LUA_TNUMBER) {
    return "clearDiseases must hold only MobSkill ids";
  }
  const double value = lua_tonumber(thread, -1);
  if (!std::isfinite(value) || value != std::trunc(value) || value < 1 ||
      value > std::numeric_limits<int32_t>::max()) {
    return "clearDiseases must hold only MobSkill ids";
  }
  const auto skill = static_cast<int32_t>(value);
  if (wz::SkillInfo::Get().GetMobSkill(skill) == nullptr) {
    return std::format("clearDiseases lists {}, which MobSkill.img lacks",
                       skill);
  }
  if (std::ranges::contains(config.clear_diseases, skill)) {
    return std::format("clearDiseases lists {} twice", skill);
  }
  config.clear_diseases.push_back(skill);
  return std::nullopt;
}

std::optional<std::string> ReadEventClearDiseases(
    lua_State* thread, const int table,
    game::field::FieldInstanceConfig& config) {
  lua_getfield(thread, table, "clearDiseases");
  const int type = lua_type(thread, -1);
  if (type == LUA_TNIL) {
    lua_pop(thread, 1);
    return std::nullopt;
  }
  const int count = type == LUA_TTABLE ? lua_objlen(thread, -1) : 0;
  if (count <= 0 ||
      std::cmp_greater(count, game::constants::kMaxClearDiseases)) {
    lua_pop(thread, 1);
    return std::format("clearDiseases must list 1 to {} MobSkill ids",
                       game::constants::kMaxClearDiseases);
  }
  config.clear_diseases.reserve(static_cast<size_t>(count));
  for (int index = 1; index <= count; ++index) {
    lua_rawgeti(thread, -1, index);
    std::optional<std::string> error = ReadEventClearDisease(thread, config);
    lua_pop(thread, 1);
    if (error) {
      lua_pop(thread, 1);
      config.clear_diseases.clear();
      return error;
    }
  }
  lua_pop(thread, 1);
  return std::nullopt;
}

std::optional<int32_t> EventIntegerAt(lua_State* thread, const int index,
                                      const int64_t low, const int64_t high) {
  if (lua_type(thread, index) != LUA_TNUMBER) {
    return std::nullopt;
  }
  const double value = lua_tonumber(thread, index);
  if (!std::isfinite(value) || value != std::trunc(value) ||
      value < static_cast<double>(low) || value > static_cast<double>(high)) {
    return std::nullopt;
  }
  return static_cast<int32_t>(value);
}

constexpr int32_t kFirstGrantSkillJobCategory = 1;
constexpr int32_t kLastGrantSkillJobCategory =
    static_cast<int32_t>(game::field::kInstanceGrantSkillJobCategories) - 1;

std::optional<std::string> ReadEventGrantSkill(
    lua_State* thread, game::field::FieldInstanceConfig& config) {
  const std::optional<int32_t> category = EventIntegerAt(
      thread, -2, kFirstGrantSkillJobCategory, kLastGrantSkillJobCategory);
  if (!category) {
    return std::format("grantSkills keys must be job categories {} to {}",
                       kFirstGrantSkillJobCategory, kLastGrantSkillJobCategory);
  }
  const std::optional<int32_t> skill_id =
      EventIntegerAt(thread, -1, 1, std::numeric_limits<int32_t>::max());
  if (!skill_id) {
    return std::format("grantSkills[{}] must be a skill id", *category);
  }
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(*skill_id);
  if (skill == nullptr || skill->max_level() < 1) {
    return std::format("grantSkills[{}] lists {}, which Skill.wz lacks",
                       *category, *skill_id);
  }
  config.grant_skills[static_cast<size_t>(*category)] = *skill_id;
  return std::nullopt;
}

std::optional<std::string> ReadEventGrantSkillsQuest(
    lua_State* thread, const int table,
    game::field::FieldInstanceConfig& config) {
  lua_getfield(thread, table, std::string(kGrantSkillsQuestKey).c_str());
  const bool absent = lua_isnil(thread, -1) != 0;
  const std::optional<int32_t> quest_id =
      absent
          ? std::nullopt
          : EventIntegerAt(thread, -1, 1, std::numeric_limits<uint16_t>::max());
  lua_pop(thread, 1);
  if (absent) {
    return std::nullopt;
  }
  if (!quest_id) {
    return std::format("{} must be a quest id", kGrantSkillsQuestKey);
  }
  config.grant_skills_quest = static_cast<uint16_t>(*quest_id);
  return std::nullopt;
}

std::optional<std::string> ReadEventGrantSkills(
    lua_State* thread, const int table,
    game::field::FieldInstanceConfig& config) {
  lua_getfield(thread, table, std::string(kGrantSkillsKey).c_str());
  const int type = lua_type(thread, -1);
  if (type == LUA_TNIL) {
    lua_pop(thread, 1);
    return std::nullopt;
  }
  if (type != LUA_TTABLE) {
    lua_pop(thread, 1);
    return "grantSkills must be a table of [jobCategory] = skillId";
  }
  lua_pushnil(thread);
  while (lua_next(thread, -2) != 0) {
    std::optional<std::string> error = ReadEventGrantSkill(thread, config);
    lua_pop(thread, 1);
    if (error) {
      lua_pop(thread, 2);
      config.grant_skills.fill(0);
      return error;
    }
  }
  lua_pop(thread, 1);
  return ReadEventGrantSkillsQuest(thread, table, config);
}

std::optional<int32_t> EventRoomIntegerField(lua_State* thread, const int table,
                                             const char* name) {
  lua_getfield(thread, table, name);
  std::optional<int32_t> value;
  if (lua_type(thread, -1) == LUA_TNUMBER) {
    const double number = lua_tonumber(thread, -1);
    if (std::isfinite(number) && number == std::trunc(number) &&
        number >= std::numeric_limits<int32_t>::min() &&
        number <= std::numeric_limits<int32_t>::max()) {
      value = static_cast<int32_t>(number);
    }
  }
  lua_pop(thread, 1);
  return value;
}

std::string EventRoomStringAt(lua_State* thread, const int index) {
  if (lua_type(thread, index) != LUA_TSTRING) {
    return {};
  }
  size_t length = 0;
  const char* text = lua_tolstring(thread, index, &length);
  return text != nullptr ? std::string(text, length) : std::string();
}

std::optional<std::string> ReadEventSharedRoomText(lua_State* thread,
                                                   const int room_table,
                                                   const char* key,
                                                   std::string& out) {
  lua_getfield(thread, room_table, key);
  out = EventRoomStringAt(thread, -1);
  lua_pop(thread, 1);
  if (out.empty() || out.size() > game::constants::kMaxSharedRoomTextLength) {
    return std::format("sharedRoom.{} must be text of 1 to {} bytes", key,
                       game::constants::kMaxSharedRoomTextLength);
  }
  return std::nullopt;
}

std::optional<std::string> ReadEventSharedRoomPortal(
    lua_State* thread, const int room_table,
    const game::field::FieldInstanceConfig& config,
    game::field::InstanceSharedRoom& room) {
  lua_getfield(thread, room_table, "entryPortal");
  const bool given = !lua_isnil(thread, -1);
  const std::string name = EventRoomStringAt(thread, -1);
  lua_pop(thread, 1);
  if (!given) {
    return std::nullopt;
  }
  const int32_t entry_field_id = config.field_ids.front();
  const wz::FieldTemplate* entry =
      wz::FieldInfo::Get().GetField(entry_field_id);
  const wz::Portal* portal = entry != nullptr && !name.empty()
                                 ? entry->GetPortalByName(name)
                                 : nullptr;
  if (portal == nullptr || !std::in_range<uint8_t>(portal->sn)) {
    return std::format(
        "sharedRoom.entryPortal must name a portal of the entry field {}",
        entry_field_id);
  }
  room.entry_portal = static_cast<uint8_t>(portal->sn);
  return std::nullopt;
}

std::optional<std::string> ReadEventSharedRoomTable(
    lua_State* thread, const int room_table,
    const game::field::FieldInstanceConfig& config,
    game::field::InstanceSharedRoom& room) {
  const std::optional<int32_t> capacity =
      EventRoomIntegerField(thread, room_table, "capacity");
  if (!capacity || *capacity < game::constants::kMinSharedRoomCapacity ||
      std::cmp_greater(*capacity, game::field::kMaxFieldInstanceMembers)) {
    return std::format("sharedRoom.capacity must be {} to {}",
                       game::constants::kMinSharedRoomCapacity,
                       game::field::kMaxFieldInstanceMembers);
  }
  room.capacity = static_cast<uint16_t>(*capacity);
  if (std::optional<std::string> error = ReadEventSharedRoomText(
          thread, room_table, "busyText", room.busy_text)) {
    return error;
  }
  if (std::optional<std::string> error = ReadEventSharedRoomText(
          thread, room_table, "fullText", room.full_text)) {
    return error;
  }
  return ReadEventSharedRoomPortal(thread, room_table, config, room);
}

std::optional<std::string> ReadEventSharedRoom(
    lua_State* thread, const int table,
    game::field::FieldInstanceConfig& config) {
  lua_getfield(thread, table, "sharedRoom");
  const int type = lua_type(thread, -1);
  if (type == LUA_TNIL) {
    lua_pop(thread, 1);
    return std::nullopt;
  }
  if (type != LUA_TTABLE) {
    lua_pop(thread, 1);
    return "sharedRoom must be a table of capacity, busyText and fullText";
  }
  game::field::InstanceSharedRoom room;
  std::optional<std::string> error =
      ReadEventSharedRoomTable(thread, lua_gettop(thread), config, room);
  lua_pop(thread, 1);
  if (error) {
    return error;
  }
  lua_getfield(thread, table, std::string(kPartyQuestKey).c_str());
  const bool party_quest = !lua_isnil(thread, -1);
  lua_pop(thread, 1);
  if (party_quest || config.whole_party_at_entry) {
    return "sharedRoom cannot be combined with a partyQuest or "
           "wholePartyAtEntry";
  }
  if (config.entry_item) {
    return "sharedRoom cannot take an entryItem";
  }
  config.shared_room = std::move(room);
  return std::nullopt;
}

const wz::FieldReactor* FindOutsideReactorPlacement(
    const wz::FieldTemplate& field, const std::string_view name) {
  const auto found =
      std::ranges::find(field.reactors(), name, &wz::FieldReactor::name);
  return found != field.reactors().end() ? &*found : nullptr;
}

std::optional<std::string> ReadEventOutsideReactorNames(
    lua_State* thread, const int outside_table, const wz::FieldTemplate& field,
    game::field::InstanceOutsideReactors& outside) {
  lua_getfield(thread, outside_table, "names");
  const int count =
      lua_type(thread, -1) == LUA_TTABLE ? lua_objlen(thread, -1) : 0;
  if (count <= 0 ||
      std::cmp_greater(count, game::constants::kMaxOutsideReactors)) {
    lua_pop(thread, 1);
    return std::format("outsideReactors.names must list 1 to {} reactor names",
                       game::constants::kMaxOutsideReactors);
  }
  for (int index = 1; index <= count; ++index) {
    lua_rawgeti(thread, -1, index);
    std::string name = EventRoomStringAt(thread, -1);
    lua_pop(thread, 1);
    if (name.empty() || std::ranges::contains(outside.names, name)) {
      lua_pop(thread, 1);
      return "outsideReactors.names must list distinct reactor names";
    }
    if (FindOutsideReactorPlacement(field, name) == nullptr) {
      lua_pop(thread, 1);
      return std::format("outsideReactors.names: field {} has no reactor '{}'",
                         field.field_id(), name);
    }
    outside.names.push_back(std::move(name));
  }
  lua_pop(thread, 1);
  return std::nullopt;
}

std::optional<std::string> CheckOutsideReactorStates(
    const wz::FieldTemplate& field,
    const game::field::InstanceOutsideReactors& outside) {
  for (const std::string& name : outside.names) {
    const wz::FieldReactor* placed = FindOutsideReactorPlacement(field, name);
    const wz::ReactorTemplate* reactor =
        placed != nullptr
            ? wz::ReactorInfo::Get().GetReactorTemplate(placed->id)
            : nullptr;
    for (const int32_t state : {outside.idle, outside.busy}) {
      if (reactor == nullptr ||
          std::ranges::none_of(reactor->states(),
                               [state](const wz::ReactorState& known) {
                                 return known.state == state;
                               })) {
        return std::format("outsideReactors: reactor '{}' has no state {}",
                           name, state);
      }
    }
  }
  return std::nullopt;
}

std::optional<std::string> ReadEventOutsideReactorsTable(
    lua_State* thread, const int outside_table,
    const game::field::FieldInstanceConfig& config,
    game::field::InstanceOutsideReactors& outside) {
  const std::optional<int32_t> field_id =
      EventRoomIntegerField(thread, outside_table, "field");
  const wz::FieldTemplate* field =
      field_id ? wz::FieldInfo::Get().GetField(*field_id) : nullptr;
  if (!field_id || field == nullptr) {
    return "outsideReactors.field must be a field id in Map.wz";
  }
  if (std::ranges::contains(config.field_ids, *field_id)) {
    return "outsideReactors.field must not be one of the event's fields";
  }
  const std::optional<int32_t> idle =
      EventRoomIntegerField(thread, outside_table, "idle");
  const std::optional<int32_t> busy =
      EventRoomIntegerField(thread, outside_table, "busy");
  if (!idle || !busy || *idle == *busy) {
    return "outsideReactors.idle and busy must be two different states";
  }
  outside.field_id = *field_id;
  outside.idle = *idle;
  outside.busy = *busy;
  if (std::optional<std::string> error = ReadEventOutsideReactorNames(
          thread, outside_table, *field, outside)) {
    return error;
  }
  return CheckOutsideReactorStates(*field, outside);
}

std::optional<std::string> ReadEventOutsideReactors(
    lua_State* thread, const int table,
    game::field::FieldInstanceConfig& config) {
  lua_getfield(thread, table, "outsideReactors");
  const int type = lua_type(thread, -1);
  if (type == LUA_TNIL) {
    lua_pop(thread, 1);
    return std::nullopt;
  }
  if (type != LUA_TTABLE) {
    lua_pop(thread, 1);
    return "outsideReactors must be a table of field, names, idle and busy";
  }
  game::field::InstanceOutsideReactors outside;
  std::optional<std::string> error = ReadEventOutsideReactorsTable(
      thread, lua_gettop(thread), config, outside);
  lua_pop(thread, 1);
  if (error) {
    return error;
  }
  config.outside_reactors = std::move(outside);
  return std::nullopt;
}

std::optional<std::string> ReadEventSquadTable(
    lua_State* thread, const int squad_table,
    const game::field::FieldInstanceConfig& config,
    game::field::InstanceSquadConfig& squad) {
  const std::optional<int32_t> capacity =
      OptionalIntField(thread, squad_table, "capacity");
  if (!capacity || *capacity < 1 ||
      std::cmp_greater(*capacity, game::constants::kMaxSquadMembers)) {
    return std::format("squad.capacity must be 1 to {}",
                       game::constants::kMaxSquadMembers);
  }
  const std::optional<int32_t> seconds =
      OptionalIntField(thread, squad_table, "registerSeconds");
  if (!seconds || *seconds < game::constants::kMinSquadRegisterSeconds ||
      *seconds > game::constants::kMaxSquadRegisterSeconds) {
    return std::format("squad.registerSeconds must be {} to {}",
                       game::constants::kMinSquadRegisterSeconds,
                       game::constants::kMaxSquadRegisterSeconds);
  }
  const int32_t min_members =
      OptionalIntField(thread, squad_table, "minMembers").value_or(1);
  if (min_members < 1 || min_members > *capacity) {
    return "squad.minMembers must be 1 to squad.capacity";
  }
  const std::optional<int32_t> lobby =
      OptionalIntField(thread, squad_table, "lobbyField");
  if (!lobby || wz::FieldInfo::Get().GetField(*lobby) == nullptr ||
      std::ranges::contains(config.field_ids, *lobby)) {
    return "squad.lobbyField must be a Map.wz field outside the event's "
           "fields";
  }
  squad.capacity = static_cast<uint16_t>(*capacity);
  squad.register_time = std::chrono::seconds(*seconds);
  squad.min_members = static_cast<uint16_t>(min_members);
  squad.lobby_field = *lobby;
  return std::nullopt;
}

std::optional<std::string> ReadEventSquad(
    lua_State* thread, const int table,
    game::field::FieldInstanceConfig& config) {
  lua_getfield(thread, table, std::string(kSquadKey).c_str());
  const int type = lua_type(thread, -1);
  if (type == LUA_TNIL) {
    lua_pop(thread, 1);
    return std::nullopt;
  }
  if (type != LUA_TTABLE) {
    lua_pop(thread, 1);
    return "squad must be a table of capacity, registerSeconds, minMembers "
           "and lobbyField";
  }
  game::field::InstanceSquadConfig squad;
  std::optional<std::string> error =
      ReadEventSquadTable(thread, lua_gettop(thread), config, squad);
  lua_pop(thread, 1);
  if (error) {
    return error;
  }
  if (config.shared_room || config.whole_party_at_entry) {
    return "squad cannot be combined with a sharedRoom or wholePartyAtEntry";
  }
  config.squad = squad;
  return std::nullopt;
}

std::optional<std::string> ReadEventTimeLimit(
    lua_State* thread, const int table,
    game::field::FieldInstanceConfig& config) {
  lua_getfield(thread, table, "timeLimit");
  const bool text = lua_type(thread, -1) == LUA_TSTRING;
  size_t length = 0;
  const char* value = text ? lua_tolstring(thread, -1, &length) : nullptr;
  const bool from_field = value != nullptr && std::string_view(value, length) ==
                                                  kEventTimeLimitFromField;
  lua_pop(thread, 1);
  if (text) {
    if (!from_field) {
      return "timeLimit must be seconds above 0 or field";
    }
    const int32_t entry_field_id = config.field_ids.front();
    const wz::FieldTemplate* entry =
        wz::FieldInfo::Get().GetField(entry_field_id);
    if (entry == nullptr || entry->time_left() <= 0) {
      return std::format(
          "timeLimit = field needs a Map.wz info/timeLeft on field {}",
          entry_field_id);
    }
    config.time_limit = std::chrono::seconds(entry->time_left());
    return std::nullopt;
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

std::optional<std::string> ReadEventMobScaling(
    lua_State* thread, const int table,
    game::field::FieldInstanceConfig& config) {
  lua_getfield(thread, table, std::string(kEventMobScalingKey).c_str());
  const int type = lua_type(thread, -1);
  size_t length = 0;
  const char* text =
      type == LUA_TSTRING ? lua_tolstring(thread, -1, &length) : nullptr;
  const std::string_view scaling =
      text != nullptr ? std::string_view(text, length) : std::string_view();
  lua_pop(thread, 1);
  if (type == LUA_TNIL) {
    return std::nullopt;
  }
  if (scaling != kEventMobScalingByCreator) {
    return "mobScaling must be leader or absent";
  }
  config.scale_mobs_by_creator = true;
  return std::nullopt;
}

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
  if (count <= 0) {
    lua_pop(thread, 1);
    return "fields must list at least one field id";
  }
  config.field_ids.reserve(static_cast<size_t>(count));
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
  lua_getfield(thread, table, "wholePartyAtEntry");
  if (!lua_isnil(thread, -1)) {
    const int32_t entrance = lua_tointeger(thread, -1);
    if (lua_type(thread, -1) != LUA_TNUMBER ||
        lua_tonumber(thread, -1) != entrance ||
        wz::FieldInfo::Get().GetField(entrance) == nullptr) {
      lua_pop(thread, 1);
      return "wholePartyAtEntry must name the public entrance field";
    }
    config.whole_party_at_entry.emplace().field_id = entrance;
  }
  lua_pop(thread, 1);
  lua_getfield(thread, table, "reviveOnWarp");
  config.revive_on_warp = lua_toboolean(thread, -1) != 0;
  lua_pop(thread, 1);
  lua_getfield(thread, table, "fieldScripts");
  config.field_scripts =
      lua_isnil(thread, -1) || lua_toboolean(thread, -1) != 0;
  lua_pop(thread, 1);
  lua_getfield(thread, table, "strictPortals");
  config.strict_portals = lua_toboolean(thread, -1) != 0;
  lua_pop(thread, 1);
  lua_getfield(thread, table, "exitPortalsReturn");
  config.exit_portals_return = lua_toboolean(thread, -1) != 0;
  lua_pop(thread, 1);
  if (std::optional<std::string> error =
          ReadEventDeathReturns(thread, table, config)) {
    return error;
  }
  if (std::optional<std::string> error =
          ReadEventDrainFields(thread, table, config)) {
    return error;
  }
  if (const std::optional<int32_t> portal =
          OptionalIntField(thread, table, "returnPortal")) {
    if (!std::in_range<uint8_t>(*portal)) {
      return "returnPortal is out of range";
    }
    config.return_portal = static_cast<uint8_t>(*portal);
  }
  if (std::optional<std::string> error =
          ReadEventTimeLimit(thread, table, config)) {
    return error;
  }
  lua_getfield(thread, table, "showClock");
  config.show_clock = lua_toboolean(thread, -1) != 0;
  lua_pop(thread, 1);
  lua_getfield(thread, table, "noFamiliar");
  config.no_familiar = lua_toboolean(thread, -1) != 0;
  lua_pop(thread, 1);
  if (std::optional<std::string> error =
          ReadEventBossEntry(thread, table, config)) {
    return error;
  }
  if (std::optional<std::string> error =
          ReadEventLives(thread, table, config)) {
    return error;
  }
  if (std::optional<std::string> error =
          ReadEventEntryItem(thread, table, config)) {
    return error;
  }
  if (std::optional<std::string> error =
          ReadEventClearDiseases(thread, table, config)) {
    return error;
  }
  if (std::optional<std::string> error =
          ReadEventGrantSkills(thread, table, config)) {
    return error;
  }
  if (std::optional<std::string> error =
          ReadEventSharedRoom(thread, table, config)) {
    return error;
  }
  if (std::optional<std::string> error =
          ReadEventOutsideReactors(thread, table, config)) {
    return error;
  }
  if (std::optional<std::string> error =
          ReadEventSquad(thread, table, config)) {
    return error;
  }
  if (std::optional<std::string> error =
          ReadEventMobScaling(thread, table, config)) {
    return error;
  }
  return ReadEventEncounter(thread, table, config);
}

}  // namespace

ScriptEngine::PooledThread ScriptEngine::AcquireEventThread() {
  if (!event_thread_pool_.empty()) {
    const PooledThread pooled = event_thread_pool_.back();
    event_thread_pool_.pop_back();
    return pooled;
  }
  lua_State* state = vm_.state();
  lua_State* thread = lua_newthread(state);
  const int ref = lua_ref(state, -1);
  lua_pop(state, 1);
  luaL_sandboxthread(thread);
  return {.thread = thread, .ref = ref};
}

void ScriptEngine::ReleaseEventThread(const PooledThread pooled) {
  if (pooled.thread == nullptr || pooled.ref == LUA_NOREF) {
    return;
  }
  lua_settop(pooled.thread, 0);
  if (lua_status(pooled.thread) == LUA_OK &&
      event_thread_pool_.size() < kMaxEventThreadPool) {
    lua_pushnil(pooled.thread);
    const bool dirty_globals = lua_next(pooled.thread, LUA_GLOBALSINDEX) != 0;
    lua_settop(pooled.thread, 0);
    if (!dirty_globals) {
      event_thread_pool_.push_back(pooled);
      return;
    }
  }
  lua_unref(vm_.state(), pooled.ref);
}

void ScriptEngine::ClearEventThreadPool() {
  lua_State* state = vm_.state();
  for (const PooledThread& pooled : event_thread_pool_) {
    if (pooled.ref != LUA_NOREF) {
      lua_unref(state, pooled.ref);
    }
  }
  event_thread_pool_.clear();
}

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
    conversation.path = script->path;
    conversation.owner = std::move(owner);
    lua_State* thread = lua_newthread(state);
    conversation.thread = thread;
    conversation.thread_ref = lua_ref(state, -1);
    lua_pop(state, 1);
    luaL_sandboxthread(thread);
    lua_setthreaddata(thread, &conversation);
    if (!PushChunk(thread, *script) || !RunToEnd(conversation, 0, 1)) {
      Close(conversation, true);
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
      Close(conversation, true);
      return std::unexpected(StartError::kLoadFailed);
    }
    if (const std::optional<std::string> error =
            ReadEventPartyQuest(thread, table, event.config)) {
      util::LogError("[Script] {}: {} ({})", script->path, *error,
                     conversation.owner);
      Close(conversation, true);
      return std::unexpected(StartError::kLoadFailed);
    }
    if (event.config.party_quest != nullptr &&
        event.config.scale_mobs_by_creator) {
      util::LogError(
          "[Script] {}: mobScaling = leader is for a plain event, a party "
          "quest sets partyQuest.mobScaling ({})",
          script->path, conversation.owner);
      Close(conversation, true);
      return std::unexpected(StartError::kLoadFailed);
    }
    for (size_t i = 0; i < kEventHookNames.size(); ++i) {
      lua_getfield(thread, table, std::string(kEventHookNames[i]).c_str());
      if (lua_isfunction(thread, -1) != 0) {
        event.hook_refs[i] = lua_ref(thread, -1);
      }
      lua_pop(thread, 1);
    }
    event.has_lives_gone_hook = event.HasHook(EventHook::kLivesGone);
    event.has_item_drop_hook = event.HasHook(EventHook::kItemDrop);
    event.has_pick_up_hook = event.HasHook(EventHook::kPickUp);
    event.has_escort_hook = event.HasHook(EventHook::kEscort);
    event.hooks_ref = lua_ref(thread, -1);
    lua_newtable(thread);
    event.state_ref = lua_ref(thread, -1);
    Close(conversation, false);
    return event;
  } catch (const std::exception& error) {
    Recover(handle, error, main_top);
    return std::unexpected(StartError::kLoadFailed);
  }
}

bool ScriptEngine::RunEventHook(const EventScript& script, const int hook_ref,
                                const std::string_view hook_name,
                                game::field::FieldInstance& instance,
                                user::User* user,
                                const std::span<const EventValue> args,
                                std::string* result, bool* returned_true) {
  if (script.hooks_ref == LUA_NOREF) {
    return true;
  }
  ended_.reset();
  Conversation& conversation = Acquire();
  const ConversationHandle handle{.index = conversation.index,
                                  .generation = conversation.generation};
  lua_State* state = vm_.state();
  const int main_top = lua_gettop(state);
  try {
    conversation.path = script.path;
    conversation.user = user;
    conversation.instance = &instance;
    conversation.event_state_ref = script.state_ref;
    const PooledThread pooled = AcquireEventThread();
    lua_State* thread = pooled.thread;
    conversation.thread = thread;
    conversation.thread_ref = pooled.ref;
    lua_setthreaddata(thread, &conversation);
    if (hook_ref != LUA_NOREF) {
      lua_getref(thread, hook_ref);
    } else {
      lua_getref(thread, script.hooks_ref);
      lua_getfield(thread, -1, std::string(hook_name).c_str());
      lua_remove(thread, -2);
      if (lua_isfunction(thread, -1) == 0) {
        conversation.thread_ref = LUA_NOREF;
        Close(conversation, false);
        ReleaseEventThread(pooled);
        return true;
      }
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
        lua_pushlstring(thread, text.data(), text.size());
      }
      ++argument_count;
    }
    const bool wants_result = result != nullptr || returned_true != nullptr;
    const bool ran =
        RunToEnd(conversation, argument_count, wants_result ? 1 : 0);
    if (ran && result != nullptr && lua_type(thread, -1) == LUA_TSTRING) {
      size_t length = 0;
      const char* text = lua_tolstring(thread, -1, &length);
      result->assign(text, std::min(length, kMaxEventResultLength));
    }
    if (ran && returned_true != nullptr) {
      *returned_true = lua_type(thread, -1) == LUA_TBOOLEAN &&
                       lua_toboolean(thread, -1) != 0;
    }
    if (ran) {
      conversation.thread_ref = LUA_NOREF;
      Close(conversation, false);
      ReleaseEventThread(pooled);
    } else {
      Close(conversation, true);
    }
    return ran;
  } catch (const std::exception& error) {
    Recover(handle, error, main_top);
    return false;
  }
}

bool ScriptEngine::CallEvent(const EventScript& script, const EventHook hook,
                             game::field::FieldInstance& instance,
                             user::User* user,
                             const std::span<const EventValue> args,
                             std::string* result) {
  const int hook_ref = script.hook_refs[std::to_underlying(hook)];
  if (hook_ref == LUA_NOREF) {
    return true;
  }
  return RunEventHook(script, hook_ref, {}, instance, user, args, result);
}

bool ScriptEngine::CallEvent(const EventScript& script,
                             const std::string_view hook,
                             game::field::FieldInstance& instance,
                             user::User* user,
                             const std::span<const EventValue> args,
                             std::string* result) {
  if (const std::optional<EventHook> known = FindKnownEventHook(hook)) {
    return CallEvent(script, *known, instance, user, args, result);
  }
  return RunEventHook(script, LUA_NOREF, hook, instance, user, args, result);
}

std::optional<bool> ScriptEngine::CallEventPredicate(
    const EventScript& script, const EventHook hook,
    game::field::FieldInstance& instance,
    const std::span<const EventValue> args) {
  const int hook_ref = script.hook_refs[std::to_underlying(hook)];
  if (hook_ref == LUA_NOREF) {
    return false;
  }
  bool returned_true = false;
  if (!RunEventHook(script, hook_ref, {}, instance, nullptr, args, nullptr,
                    &returned_true)) {
    return std::nullopt;
  }
  return returned_true;
}

void ScriptEngine::ReleaseEvent(EventScript& script) {
  lua_State* state = vm_.state();
  for (int& ref : script.hook_refs) {
    if (ref != LUA_NOREF) {
      lua_unref(state, ref);
      ref = LUA_NOREF;
    }
  }
  if (script.hooks_ref != LUA_NOREF) {
    lua_unref(state, script.hooks_ref);
    script.hooks_ref = LUA_NOREF;
  }
  if (script.state_ref != LUA_NOREF) {
    lua_unref(state, script.state_ref);
    script.state_ref = LUA_NOREF;
  }
}

AnswerResult ScriptEngine::Answer(const ConversationHandle handle,
                                  net::InPacket& packet) {
  ended_.reset();
  Conversation* conversation = Find(handle);
  if (conversation == nullptr || !conversation->awaiting_answer()) {
    return AnswerResult::kNoConversation;
  }
  if (const std::span<const uint8_t> unread = packet.unread();
      !unread.empty() && IsDirectionAnswer(unread.front())) {
    const int main_top = lua_gettop(vm_.state());
    try {
      return AnswerDirection(*conversation, packet);
    } catch (const std::exception& error) {
      Recover(handle, error, main_top);
      return AnswerResult::kRejected;
    }
  }
  const auto* dialog =
      std::get_if<Conversation::AwaitingDialog>(&conversation->phase);
  if (dialog == nullptr) {
    return AnswerResult::kNoConversation;
  }
  std::expected<ScriptAnswer, AnswerReject> answer =
      ValidateAnswer(dialog->message, packet);
  if (!answer) {
    util::LogWarn("[Script] {}: rejected an answer, {} ({})",
                  conversation->path, AnswerRejectName(answer.error()),
                  conversation->owner);
    Close(*conversation, true);
    return AnswerResult::kRejected;
  }
  Conversation& open = *conversation;
  lua_State* thread = open.thread;
  const int main_top = lua_gettop(vm_.state());
  try {
    return std::visit(
        [&]<typename T>(T& value) -> AnswerResult {
          if constexpr (std::is_same_v<T, EndChat>) {
            Close(open, true);
            return AnswerResult::kEndChat;
          } else if constexpr (std::is_same_v<T, SayPrev> ||
                               std::is_same_v<T, SayNext>) {
            const bool forward = std::is_same_v<T, SayNext>;
            if (forward && open.page + 1 >= open.pages.size()) {
              Resume(open, 0);
              return AnswerResult::kAccepted;
            }
            if (forward) {
              ++open.page;
            } else if (open.page > 0) {
              --open.page;
            }
            const SayPage& page = open.pages[open.page];
            open.phase = Conversation::AwaitingDialog{.message = page.say};
            SendMessage(open, page.speaker, page.say);
            return AnswerResult::kAccepted;
          } else {
            if constexpr (std::is_same_v<T, bool>) {
              lua_pushboolean(thread, value ? 1 : 0);
            } else if constexpr (std::is_same_v<T, int32_t>) {
              lua_pushinteger(thread, value);
            } else if constexpr (std::is_same_v<T, std::vector<int32_t>>) {
              lua_createtable(thread, static_cast<int>(value.size()), 0);
              for (size_t i = 0; i < value.size(); ++i) {
                lua_pushinteger(thread, value[i]);
                lua_rawseti(thread, -2, static_cast<int>(i + 1));
              }
            } else {
              lua_pushlstring(thread, value.data(), value.size());
            }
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

AnswerResult ScriptEngine::AnswerDirection(Conversation& conversation,
                                           net::InPacket& packet) {
  const auto* direction =
      std::get_if<Conversation::AwaitingDirection>(&conversation.phase);
  if (direction == nullptr) {
    util::LogWarn(
        "[Script] {}: dropped a direction answer nothing waits for ({})",
        conversation.path, conversation.owner);
    return AnswerResult::kDropped;
  }
  const std::expected<ScriptAnswer, AnswerReject> answer =
      ValidateDirectionAnswer(direction->message, packet);
  if (!answer) {
    util::LogWarn("[Script] {}: dropped a direction answer, {} ({})",
                  conversation.path, AnswerRejectName(answer.error()),
                  conversation.owner);
    return AnswerResult::kDropped;
  }
  lua_State* thread = conversation.thread;
  int results = 0;
  if (const bool* done = std::get_if<bool>(&*answer)) {
    lua_pushboolean(thread, *done ? 1 : 0);
    results = 1;
  } else if (const int32_t* number = std::get_if<int32_t>(&*answer)) {
    lua_pushinteger(thread, *number);
    results = 1;
  }
  Resume(conversation, results);
  return AnswerResult::kAccepted;
}

void ScriptEngine::Cancel(const ConversationHandle handle) {
  if (Conversation* conversation = Find(handle)) {
    Close(*conversation, true);
  }
}

void ScriptEngine::Tick(const std::chrono::steady_clock::time_point now) {
  if (open_count_ == 0 || now <= next_deadline_) {
    return;
  }
  const auto previous_deadline = next_deadline_;
  next_deadline_ = std::chrono::steady_clock::time_point::max();
  try {
    expired_asks_.clear();
    for (Conversation& conversation : conversations_) {
      const std::optional<std::chrono::steady_clock::time_point> deadline =
          conversation.ask_deadline();
      if (!deadline) {
        continue;
      }
      if (*deadline >= now) {
        next_deadline_ = std::min(next_deadline_, *deadline);
        continue;
      }
      if (const auto* direction =
              std::get_if<Conversation::AwaitingDirection>(&conversation.phase);
          direction != nullptr && ResumesOnExpiry(direction->message)) {
        expired_asks_.push_back(
            ConversationHandle{.index = conversation.index,
                               .generation = conversation.generation});
        continue;
      }
      util::LogInfo("[Script] {}: no answer in time ({})", conversation.path,
                    conversation.owner);
      Close(conversation, true);
    }
    for (const ConversationHandle handle : expired_asks_) {
      ResumeExpired(handle);
    }
  } catch (...) {
    next_deadline_ = std::min(next_deadline_, previous_deadline);
    throw;
  }
}

void ScriptEngine::ResumeExpired(const ConversationHandle handle) {
  Conversation* conversation = Find(handle);
  if (conversation == nullptr ||
      !std::holds_alternative<Conversation::AwaitingDirection>(
          conversation->phase)) {
    return;
  }
  util::LogInfo("[Script] {}: no answer in time, going on ({})",
                conversation->path, conversation->owner);
  user::User* user = conversation->user;
  ended_.reset();
  const int main_top = lua_gettop(vm_.state());
  try {
    lua_pushboolean(conversation->thread, 0);
    Resume(*conversation, 1);
  } catch (const std::exception& error) {
    Recover(handle, error, main_top);
  }
  if (user != nullptr && on_ask_expired_) {
    on_ask_expired_(*user, handle);
  }
}

bool ScriptEngine::IsOpen(const ConversationHandle handle) const {
  return handle.index < conversations_.size() &&
         conversations_[handle.index].generation == handle.generation &&
         conversations_[handle.index].open();
}

Conversation& ScriptEngine::OwnConversation(lua_State* thread) {
  const Conversation* current = RunningConversation(thread);
  if (current == nullptr || current->index >= conversations_.size() ||
      &conversations_[current->index] != current) {
    luaL_error(thread, "dialogs can only be shown by the conversation itself");
  }
  if (current->instance != nullptr) {
    luaL_error(thread, "an event hook cannot show a dialog");
  }
  return conversations_[current->index];
}

int ScriptEngine::AskDirection(lua_State* thread,
                               const DirectionMessage message,
                               const net::OutPacket& packet,
                               const std::chrono::steady_clock::duration wait) {
  Conversation& conversation = OwnConversation(thread);
  if (packet.size() > net::kMaxPacketSize) {
    luaL_error(thread, "direction event is %d bytes, a packet holds at most %d",
               static_cast<int>(packet.size()),
               static_cast<int>(net::kMaxPacketSize));
  }
  conversation.pages.clear();
  conversation.page = 0;
  if (conversation.sink) {
    conversation.sink(packet);
  }
  const std::chrono::steady_clock::duration slack =
      ResumesOnExpiry(message) ? std::chrono::steady_clock::duration::zero()
                               : config_.direction_answer_timeout;
  const auto deadline = std::chrono::steady_clock::now() + wait + slack;
  conversation.phase =
      Conversation::AwaitingDirection{.message = message, .deadline = deadline};
  next_deadline_ = std::min(next_deadline_, deadline);
  return lua_yield(thread, 0);
}

int ScriptEngine::Ask(lua_State* thread, const ScriptSpeaker& speaker,
                      ScriptMessage message) {
  Conversation* conversation = &OwnConversation(thread);
  ScriptSpeaker shown = speaker;
  // Esc ends a scene or an entry script, which nothing in the field replays
  if (conversation->field_entry || conversation->direction_scene) {
    shown.param = shown.param | DialogParam::kNoEsc;
  }
  const net::OutPacket packet =
      net::packets::script_man::ScriptMessage(shown, message);
  if (packet.size() > net::kMaxPacketSize) {
    luaL_error(thread, "dialog is %d bytes, a packet holds at most %d",
               static_cast<int>(packet.size()),
               static_cast<int>(net::kMaxPacketSize));
  }
  if (const Say* say = std::get_if<Say>(&message)) {
    conversation->pages.push_back({.speaker = shown, .say = *say});
    if (conversation->pages.size() > kMaxSayPages) {
      conversation->pages.erase(conversation->pages.begin());
    }
    conversation->page = conversation->pages.size() - 1;
  } else {
    conversation->pages.clear();
    conversation->page = 0;
  }
  if (conversation->sink) {
    conversation->sink(packet);
  }
  conversation->phase =
      Conversation::AwaitingDialog{.message = std::move(message)};
  return lua_yield(thread, 0);
}

std::optional<EndedAction> ScriptEngine::TakeEndAction(
    const ConversationHandle handle) {
  if (!ended_ || ended_->first != handle) {
    return std::nullopt;
  }
  std::optional<EndedAction> action = std::move(ended_->second);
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
  conversation->phase = Conversation::Ending{.action = std::move(action)};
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
  LoadedChunk& chunk = chunks_[script.chunk_name];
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
  conversation.phase = Conversation::Running{};
  vm_.BeginResume();
  const int status = lua_resume(thread, nullptr, argument_count);
  vm_.EndResume();
  if (status == LUA_YIELD && conversation.awaiting_answer()) {
    return;
  }
  auto* ending = status == LUA_YIELD
                     ? std::get_if<Conversation::Ending>(&conversation.phase)
                     : nullptr;
  const bool finished = status == LUA_OK || ending != nullptr;
  if (ending != nullptr) {
    ended_.emplace(
        ConversationHandle{.index = conversation.index,
                           .generation = conversation.generation},
        EndedAction{.action = std::move(ending->action),
                    .from_portal = conversation.source_portal != nullptr});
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
  Close(conversation, !finished);
  if (status == LUA_ERRMEM) {
    lua_gc(vm_.state(), LUA_GCCOLLECT, 0);
  }
}

void ScriptEngine::Close(Conversation& conversation, const bool aborted) {
  if (conversation.thread != nullptr) {
    lua_setthreaddata(conversation.thread, nullptr);
  }
  if (conversation.thread_ref != LUA_NOREF) {
    lua_unref(vm_.state(), conversation.thread_ref);
  }
  const uint32_t index = conversation.index;
  const uint32_t generation = conversation.generation + 1;
  ConversationClosed on_close = std::move(conversation.on_close);
  const ConversationEnd end{
      .handle = {.index = index, .generation = conversation.generation},
      .aborted = aborted,
      .direction_scene = conversation.direction_scene};
  conversation = Conversation{};
  conversation.index = index;
  conversation.generation = generation;
  free_slots_.push_back(index);
  --open_count_;
  if (on_close) {
    on_close(end);
  }
}

// Logs before closing because a Luau error message lives on the thread's stack
void ScriptEngine::Recover(const ConversationHandle handle,
                           const std::exception& error, const int main_top) {
  if (Conversation* conversation = Find(handle)) {
    util::LogError("[Script] {}: {} ({})", conversation->path, error.what(),
                   FormatConversationOwner(*conversation));
    Close(*conversation, true);
  } else {
    util::LogError("[Script] {}", error.what());
  }
  lua_settop(vm_.state(), main_top);
  lua_gc(vm_.state(), LUA_GCCOLLECT, 0);
}

void ScriptEngine::ResetChunks() {
  for (const auto& [name, chunk] : chunks_) {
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
