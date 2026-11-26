#include <lua.h>
#include <lualib.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "game/constants/script/script_constants.h"
#include "game/field/defense/defense_game.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/field_manager.h"
#include "game/field/party_quest/party_quest.h"
#include "game/field/pool/npc_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/npc/npc.h"
#include "game/quest/quest_demand.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/field/npc_pool_packet.h"
#include "script/binding/binding.h"
#include "script/binding/instance.h"
#include "script/binding/spawn.h"
#include "script/conversation.h"
#include "user/quest/user_quests.h"
#include "user/user.h"
#include "wz/field_info.h"
#include "wz/quest_info.h"

namespace lonems::script {

namespace {

using game::field::FieldClock;

game::field::FieldInstance& Resolve(const Instance& self,
                                    const ScriptArgs& args) {
  const Conversation* conversation = RunningConversation(args.state());
  if (conversation == nullptr || conversation->instance == nullptr ||
      conversation->instance->id() != self.instance_id) {
    luaL_error(args.state(), "instance %u is not running this hook",
               self.instance_id);
  }
  return *conversation->instance;
}

int32_t CheckInstanceField(const game::field::FieldInstance& instance,
                           const ScriptArgs& args, const int index) {
  const int32_t field_id = args.CheckInt(index);
  if (!instance.Contains(field_id)) {
    luaL_error(args.state(), "field %d is not in this instance", field_id);
  }
  return field_id;
}

std::optional<uint8_t> OptPortal(const ScriptArgs& args, const int index) {
  if (args.IsNone(index)) {
    return std::nullopt;
  }
  const int32_t portal = args.CheckInt(index);
  if (!std::in_range<uint8_t>(portal)) {
    luaL_argerror(args.state(), index + 1, "portal id out of range");
  }
  return static_cast<uint8_t>(portal);
}

}  // namespace

LONEMS_SCRIPT_PROPERTY(Instance, id, "number") {
  return args.Return(static_cast<int64_t>(Resolve(self, args).id()));
}

LONEMS_SCRIPT_PROPERTY(Instance, name, "string") {
  return args.Return(Resolve(self, args).name());
}

LONEMS_SCRIPT_PROPERTY(Instance, entryField, "number") {
  return args.Return(Resolve(self, args).entry_field_id());
}

LONEMS_SCRIPT_PROPERTY(Instance, returnField, "number") {
  return args.Return(Resolve(self, args).return_field());
}

LONEMS_SCRIPT_METHOD(Instance, setReturnField,
                     "(self, fieldId: number) -> ()") {
  game::field::FieldInstance& instance = Resolve(self, args);
  const int32_t field_id = args.CheckInt(1);
  if (wz::FieldInfo::Get().GetField(field_id) == nullptr ||
      instance.Contains(field_id)) {
    luaL_argerror(args.state(), args.stack_index(1),
                  "not a shared field in Map.wz");
  }
  instance.set_return_field(field_id);
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_PROPERTY(Instance, userCount, "number") {
  return args.Return(static_cast<int64_t>(Resolve(self, args).user_count()));
}

// The table one instance keeps for its own state across hooks
LONEMS_SCRIPT_PROPERTY(Instance, state, "{ [string]: any }") {
  static_cast<void>(Resolve(self, args));
  lua_getref(args.state(), RunningConversation(args.state())->event_state_ref);
  return 1;
}

LONEMS_SCRIPT_METHOD(Instance, members, "(self) -> { number }") {
  const game::field::FieldInstance& instance = Resolve(self, args);
  lua_State* state = args.state();
  lua_createtable(state, static_cast<int>(instance.members().size()), 0);
  int index = 1;
  for (const uint32_t member : instance.members()) {
    lua_pushnumber(state, static_cast<double>(member));
    lua_rawseti(state, -2, index++);
  }
  return 1;
}

LONEMS_SCRIPT_METHOD(Instance, spawnMobs,
                     "(self, fieldId: number, mobId: number, x: number, y: "
                     "number, count: number?) -> { number }") {
  game::field::FieldInstance& instance = Resolve(self, args);
  const int32_t field_id = CheckInstanceField(instance, args, 1);
  game::field::Field* field = instance.GetField(field_id, FieldClock::now());
  if (field == nullptr) {
    luaL_error(args.state(), "instance %u is closing", instance.id());
  }
  return PushSpawnedMobs(args, *field, args.CheckInt(2), args.CheckInt(3),
                         args.CheckInt(4), args.OptInt(5, 1), 6);
}

namespace {

game::field::Field& LiveInstanceField(game::field::FieldInstance& instance,
                                      const ScriptArgs& args) {
  const int32_t field_id = CheckInstanceField(instance, args, 1);
  game::field::Field* field = instance.GetField(field_id, FieldClock::now());
  if (field == nullptr) {
    luaL_error(args.state(), "instance %u is closing", instance.id());
  }
  return *field;
}

}  // namespace

LONEMS_SCRIPT_METHOD(Instance, spawnReactor,
                     "(self, fieldId: number, templateId: number, x: number, "
                     "y: number, flip: boolean?) -> number") {
  return PushSpawnedReactor(args, LiveInstanceField(Resolve(self, args), args),
                            2);
}

LONEMS_SCRIPT_METHOD(
    Instance, createObstacleAtoms,
    "(self, fieldId: number, atoms: { { type: number, x: number, y: number, "
    "speed: number, speedFactor: number, radius: number, damagePercent: "
    "number, delay: number, distance: number, angle: number } }) -> ()") {
  CreateObstacleAtoms(args, LiveInstanceField(Resolve(self, args), args), 2);
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(Instance, clearObstacleAtoms,
                     "(self, fieldId: number) -> ()") {
  LiveInstanceField(Resolve(self, args), args).ClearObstacleAtoms();
  return ScriptArgs::Return();
}

namespace {

std::string_view CheckInstanceEffectPath(const ScriptArgs& args,
                                         const int index) {
  const std::string_view path = args.CheckString(index);
  if (path.empty() || path.size() > game::constants::kMaxScriptPathLength) {
    luaL_argerror(args.state(), args.stack_index(index),
                  "path must hold 1 to 256 characters");
  }
  return path;
}

uint32_t CheckInstanceCharacterId(const ScriptArgs& args, const int index) {
  const int64_t character_id = args.CheckInt64(index);
  if (character_id <= 0 || !std::in_range<uint32_t>(character_id)) {
    luaL_argerror(args.state(), args.stack_index(index),
                  "character id out of range");
  }
  return static_cast<uint32_t>(character_id);
}

}  // namespace

LONEMS_SCRIPT_METHOD(Instance, npcShow,
                     "(self, fieldId: number, templateId: number, view: "
                     "boolean) -> boolean") {
  game::field::Field& field = LiveInstanceField(Resolve(self, args), args);
  const int32_t template_id = args.CheckInt(2);
  luaL_checktype(args.state(), args.stack_index(3), LUA_TBOOLEAN);
  const game::npc::NpcView view{.view = args.OptBool(3, true),
                                .name_tag = true};
  const game::npc::Npc* placed = field.npc_pool().FindByTemplate(template_id);
  game::npc::Npc* npc =
      placed != nullptr ? field.npc_pool().Find(placed->object_id()) : nullptr;
  if (npc == nullptr) {
    return args.Return(false);
  }
  npc->set_view(view);
  field.user_pool().Broadcast(
      net::packets::npc_pool::NpcViewOrHide(npc->object_id(), view));
  return args.Return(true);
}

LONEMS_SCRIPT_METHOD(Instance, screenEffect,
                     "(self, fieldId: number, path: string) -> ()") {
  const game::field::Field& field =
      LiveInstanceField(Resolve(self, args), args);
  field.user_pool().Broadcast(
      net::packets::field::FieldEffectScreen(CheckInstanceEffectPath(args, 2)));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(Instance, livesLeft,
                     "(self, characterId: number) -> number") {
  return args.Return(
      Resolve(self, args).LivesLeft(CheckInstanceCharacterId(args, 1)));
}

LONEMS_SCRIPT_METHOD(Instance, deaths,
                     "(self, characterId: number) -> number") {
  return args.Return(
      Resolve(self, args).Deaths(CheckInstanceCharacterId(args, 1)));
}

LONEMS_SCRIPT_METHOD(Instance, mobCount,
                     "(self, fieldId: number, mobId: number?) -> number") {
  const game::field::FieldInstance& instance = Resolve(self, args);
  const int32_t field_id = CheckInstanceField(instance, args, 1);
  const game::field::Field* field = instance.manager().Find(
      {.field_id = field_id, .instance = instance.id()});
  return args.Return(static_cast<int64_t>(
      field != nullptr ? field->CountMobs(args.OptInt(2, 0)) : 0));
}

LONEMS_SCRIPT_METHOD(Instance, removeMobs,
                     "(self, fieldId: number) -> number") {
  const game::field::FieldInstance& instance = Resolve(self, args);
  const int32_t field_id = CheckInstanceField(instance, args, 1);
  game::field::Field* field = instance.manager().Find(
      {.field_id = field_id, .instance = instance.id()});
  return args.Return(static_cast<int64_t>(
      field != nullptr ? field->RemoveMobs(FieldClock::now()) : 0));
}

LONEMS_SCRIPT_METHOD(Instance, setTimer,
                     "(self, name: string, seconds: number) -> boolean") {
  return args.Return(Resolve(self, args)
                         .SetTimer(args.CheckString(1),
                                   std::chrono::seconds(args.CheckInt(2)),
                                   FieldClock::now()));
}

LONEMS_SCRIPT_METHOD(Instance, cancelTimer, "(self, name: string) -> boolean") {
  return args.Return(Resolve(self, args).CancelTimer(args.CheckString(1)));
}

LONEMS_SCRIPT_METHOD(Instance, setTimeLimit, "(self, seconds: number) -> ()") {
  Resolve(self, args)
      .SetTimeLimit(std::chrono::seconds(args.CheckInt(1)), FieldClock::now());
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(Instance, warp,
                     "(self, characterId: number, fieldId: number, portal: "
                     "number?) -> ()") {
  const int64_t character_id = args.CheckInt64(1);
  if (character_id <= 0 || !std::in_range<uint32_t>(character_id)) {
    luaL_argerror(args.state(), 2, "character id out of range");
  }
  Resolve(self, args)
      .QueueWarp({.character_id = static_cast<uint32_t>(character_id),
                  .field_id = args.CheckInt(2),
                  .portal = OptPortal(args, 3),
                  .inside = true});
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(Instance, warpAll,
                     "(self, fieldId: number, portal: number?) -> ()") {
  Resolve(self, args)
      .QueueWarp({.character_id = 0,
                  .field_id = args.CheckInt(1),
                  .portal = OptPortal(args, 2),
                  .inside = true});
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(
    Instance, forfeitQuest,
    "(self, characterId: number, questId: number) -> boolean") {
  const game::field::FieldInstance& instance = Resolve(self, args);
  const int64_t character_id = args.CheckInt64(1);
  if (!std::in_range<uint32_t>(character_id)) {
    luaL_argerror(args.state(), 2, "character id out of range");
  }
  const wz::QuestTemplate* quest =
      wz::QuestInfo::Get().GetQuest(args.CheckInt(2));
  user::User* user = instance.FindUser(static_cast<uint32_t>(character_id));
  return args.Return(quest != nullptr && user != nullptr &&
                     user->quests().ResignQuest(*quest));
}

namespace {

constexpr size_t kMaxInstanceQuestExKeyLength = 32;
constexpr size_t kMaxInstanceQuestExValueLength = 64;

bool IsInstanceQuestExText(const std::string_view text) {
  return text.find_first_of("=;") == std::string_view::npos;
}

std::string_view CheckInstanceQuestExText(const ScriptArgs& args,
                                          const int index,
                                          const size_t max_length,
                                          const bool allow_empty) {
  const std::string_view text = args.CheckString(index);
  if ((!allow_empty && text.empty()) || text.size() > max_length ||
      !IsInstanceQuestExText(text)) {
    luaL_argerror(args.state(), args.stack_index(index),
                  "quest ex text must be short and hold no = or ;");
  }
  return text;
}

}  // namespace

LONEMS_SCRIPT_METHOD(Instance, setQuestExFor,
                     "(self, quest: number, key: string, value: string, "
                     "gate: number?) -> number") {
  const game::field::FieldInstance& instance = Resolve(self, args);
  const int32_t quest = args.CheckInt(1);
  if (quest <= 0 || !std::in_range<uint16_t>(quest)) {
    luaL_argerror(args.state(), args.stack_index(1), "quest id out of range");
  }
  const int32_t gate = args.OptInt(4, quest);
  if (gate <= 0 || !std::in_range<uint16_t>(gate)) {
    luaL_argerror(args.state(), args.stack_index(4), "gate quest out of range");
  }
  const std::string_view key =
      CheckInstanceQuestExText(args, 2, kMaxInstanceQuestExKeyLength, false);
  const std::string_view value =
      CheckInstanceQuestExText(args, 3, kMaxInstanceQuestExValueLength, true);
  const auto quest_id = static_cast<uint16_t>(quest);
  const auto gate_id = static_cast<uint16_t>(gate);
  int64_t credited = 0;
  for (const uint32_t member : instance.members()) {
    user::User* user = instance.FindUser(member);
    if (user == nullptr ||
        game::quest::GetQuestState(user->character_data(), gate_id) !=
            game::quest::QuestState::kPerform) {
      continue;
    }
    user->quests().SetQuestEx(quest_id, key, value);
    ++credited;
  }
  return args.Return(credited);
}

namespace {

uint16_t CheckInstanceQuestExQuest(const ScriptArgs& args, const int index) {
  const int32_t quest = args.CheckInt(index);
  if (quest <= 0 || !std::in_range<uint16_t>(quest)) {
    luaL_argerror(args.state(), args.stack_index(index),
                  "quest id out of range");
  }
  return static_cast<uint16_t>(quest);
}

user::User* FindInstanceQuestExUser(const game::field::FieldInstance& instance,
                                    const ScriptArgs& args) {
  const int64_t character_id = args.CheckInt64(1);
  if (!std::in_range<uint32_t>(character_id)) {
    luaL_argerror(args.state(), args.stack_index(1),
                  "character id out of range");
  }
  return instance.FindUser(static_cast<uint32_t>(character_id));
}

}  // namespace

// One member's QuestEx whatever the quest's state, empty when not inside
LONEMS_SCRIPT_METHOD(Instance, questEx,
                     "(self, characterId: number, questId: number, key: "
                     "string) -> string") {
  const game::field::FieldInstance& instance = Resolve(self, args);
  const user::User* user = FindInstanceQuestExUser(instance, args);
  const uint16_t quest_id = CheckInstanceQuestExQuest(args, 2);
  const std::string_view key =
      CheckInstanceQuestExText(args, 3, kMaxInstanceQuestExKeyLength, false);
  return args.Return(user != nullptr
                         ? user->character_data().GetQuestEx(quest_id, key)
                         : std::string_view{});
}

LONEMS_SCRIPT_METHOD(Instance, setQuestEx,
                     "(self, characterId: number, questId: number, key: "
                     "string, value: string) -> boolean") {
  const game::field::FieldInstance& instance = Resolve(self, args);
  user::User* user = FindInstanceQuestExUser(instance, args);
  const uint16_t quest_id = CheckInstanceQuestExQuest(args, 2);
  const std::string_view key =
      CheckInstanceQuestExText(args, 3, kMaxInstanceQuestExKeyLength, false);
  const std::string_view value =
      CheckInstanceQuestExText(args, 4, kMaxInstanceQuestExValueLength, true);
  if (user == nullptr) {
    return args.Return(false);
  }
  user->quests().SetQuestEx(quest_id, key, value);
  return args.Return(true);
}

LONEMS_SCRIPT_METHOD(Instance, setSessionValue,
                     "(self, key: string, value: string) -> ()") {
  const game::field::FieldInstance& instance = Resolve(self, args);
  const std::string_view key = args.CheckString(1);
  const std::string_view value = args.CheckString(2);
  if (key.empty() || key.size() > user::kMaxSessionValueKeyLength ||
      value.size() > user::kMaxSessionValueLength) {
    luaL_argerror(args.state(), args.stack_index(1),
                  "session value key or value out of bounds");
  }
  for (const uint32_t member : instance.members()) {
    if (user::User* user = instance.FindUser(member)) {
      static_cast<void>(user->SetSessionValue(key, value));
    }
  }
  return ScriptArgs::Return();
}

// Starts the encounter registered for the entry field, once per instance
LONEMS_SCRIPT_METHOD(Instance, startEncounter, "(self) -> boolean") {
  return args.Return(Resolve(self, args).StartEncounter(FieldClock::now()) ==
                     game::field::EncounterStartResult::kStarted);
}

// Starts the fieldType 38 defense of an instanced field, once
LONEMS_SCRIPT_METHOD(Instance, startDefense,
                     "(self, fieldId: number) -> boolean") {
  game::field::Field* field = Resolve(self, args).FindField(args.CheckInt(1));
  game::field::DefenseGame* defense =
      field != nullptr ? field->defense() : nullptr;
  return args.Return(defense != nullptr && defense->Start(FieldClock::now()));
}

LONEMS_SCRIPT_METHOD(
    Instance, defenseResult,
    "(self, fieldId: number) -> { cleared: boolean, waves: number, life: "
    "number }?") {
  const game::field::Field* field =
      Resolve(self, args).FindField(args.CheckInt(1));
  const game::field::DefenseGame* defense =
      field != nullptr ? field->defense() : nullptr;
  if (defense == nullptr || !defense->outcome()) {
    lua_pushnil(args.state());
    return 1;
  }
  const game::field::DefenseOutcome& outcome = *defense->outcome();
  lua_State* state = args.state();
  lua_createtable(state, 0, 3);
  lua_pushboolean(state, outcome.cleared ? 1 : 0);
  lua_setfield(state, -2, "cleared");
  lua_pushinteger(state, outcome.waves_cleared);
  lua_setfield(state, -2, "waves");
  lua_pushinteger(state, outcome.life);
  lua_setfield(state, -2, "life");
  return 1;
}

LONEMS_SCRIPT_PROPERTY(Instance, encounterRunning, "boolean") {
  return args.Return(Resolve(self, args).running_encounter() != nullptr);
}

LONEMS_SCRIPT_PROPERTY(Instance, encounterCleared, "boolean") {
  return args.Return(Resolve(self, args).encounter_cleared());
}

LONEMS_SCRIPT_METHOD(Instance, finish, "(self) -> ()") {
  Resolve(self, args).Finish(game::field::FieldInstanceEndReason::kFinished);
  return ScriptArgs::Return();
}

// The current stage's mobs, reactors, counters and exits again, next tick
LONEMS_SCRIPT_METHOD(Instance, resetStage, "(self) -> boolean") {
  game::field::FieldInstance& instance = Resolve(self, args);
  const game::field::PartyQuestRun* run = instance.party_quest();
  if (run == nullptr || run->stage() < 0) {
    return args.Return(false);
  }
  game::field::InstancePartyQuestRequest request;
  request.kind = game::field::PartyQuestRequestKind::kResetStage;
  request.stage = run->stage();
  return args.Return(instance.QueuePartyQuestRequest(std::move(request)));
}

}  // namespace lonems::script
