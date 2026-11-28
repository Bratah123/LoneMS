#include <lua.h>
#include <lualib.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "game/constants/instance/squad_constants.h"
#include "script/binding/binding.h"
#include "script/binding/user.h"
#include "script/conversation.h"
#include "script/script_engine.h"
#include "server/channel/squad.h"
#include "user/user.h"
#include "user/world_notifier.h"

namespace lonems::script {
namespace {

const SquadEvent& CheckSquadEvent(const ScriptArgs& args, const int index) {
  const std::string_view name = args.CheckString(index);
  const SquadEvent* event =
      name.size() <= game::constants::kMaxSquadEventNameLength
          ? ScriptEngine::From(args.state()).FindSquadEvent(name)
          : nullptr;
  if (event == nullptr) {
    std::array<char, game::constants::kMaxSquadEventNameLength + 1> shown{};
    std::copy_n(name.begin(), std::min(name.size(), shown.size() - 1),
                shown.begin());
    luaL_error(args.state(), "'%s' names no event with a squad", shown.data());
  }
  return *event;
}

server::SquadRegistry& CheckSquadRegistry(const ScriptArgs& args,
                                          const user::User& user) {
  user::WorldNotifier* notifier = user.world_notifier();
  server::SquadRegistry* squads =
      notifier != nullptr ? notifier->FindSquadRegistry() : nullptr;
  if (squads == nullptr) {
    luaL_error(args.state(), "squads run only on a channel");
  }
  return *squads;
}

int ReturnSquadRefusal(const ScriptArgs& args,
                       const std::optional<server::SquadRefusal> refusal) {
  if (!refusal) {
    lua_pushnil(args.state());
    return 1;
  }
  return args.Return(server::SquadRefusalName(*refusal));
}

void SetSquadInteger(lua_State* state, const char* key, const int64_t value) {
  lua_pushnumber(state, static_cast<double>(value));
  lua_setfield(state, -2, key);
}

void SetSquadBoolean(lua_State* state, const char* key, const bool value) {
  lua_pushboolean(state, value ? 1 : 0);
  lua_setfield(state, -2, key);
}

void SetSquadString(lua_State* state, const char* key,
                    const std::string_view value) {
  lua_pushlstring(state, value.data(), value.size());
  lua_setfield(state, -2, key);
}

void PushSquadMembers(lua_State* state, const server::Squad* squad) {
  const int count =
      squad != nullptr ? static_cast<int>(squad->members.size()) : 0;
  lua_createtable(state, count, 0);
  for (int index = 0; index < count; ++index) {
    const std::string_view name = squad->members[index].name.view();
    lua_pushlstring(state, name.data(), name.size());
    lua_rawseti(state, -2, index + 1);
  }
}

std::string_view SquadStateName(const server::Squad* squad,
                                const bool fighting) {
  if (squad != nullptr && squad->registering()) {
    return "open";
  }
  return fighting ? "fighting" : "none";
}

int64_t SquadSecondsLeft(const server::Squad* squad) {
  const auto* registering =
      squad != nullptr ? std::get_if<server::SquadRegistering>(&squad->phase)
                       : nullptr;
  if (registering == nullptr) {
    return 0;
  }
  const auto left = std::chrono::ceil<std::chrono::seconds>(
      registering->deadline - server::SquadClock::now());
  return std::max<int64_t>(left.count(), 0);
}

}  // namespace

LONEMS_SCRIPT_METHOD(
    User, squadInfo,
    "(self, event: string) -> {state: string, leader: string?, members: "
    "{string}, capacity: number, secondsLeft: number, isLeader: boolean, "
    "isMember: boolean, channel: number, onChannel: boolean}") {
  lua_State* state = args.state();
  const user::User& user = ResolveUser(self, state);
  const SquadEvent& event = CheckSquadEvent(args, 1);
  server::SquadRegistry& squads = CheckSquadRegistry(args, user);
  const bool fighting = squads.IsFighting(event);
  const server::Squad* squad = squads.Find(event.name);
  const std::optional<uint8_t> channel =
      server::SquadRegistry::EventChannel(event);
  lua_createtable(state, 0, 9);
  SetSquadString(state, "state", SquadStateName(squad, fighting));
  if (squad != nullptr && !squad->members.empty()) {
    SetSquadString(state, "leader", squad->members[0].name.view());
  }
  PushSquadMembers(state, squad);
  lua_setfield(state, -2, "members");
  SetSquadInteger(state, "capacity", event.squad.capacity);
  SetSquadInteger(state, "secondsLeft", SquadSecondsLeft(squad));
  SetSquadBoolean(
      state, "isLeader",
      squad != nullptr && squad->leader_id() == user.character_id());
  SetSquadBoolean(
      state, "isMember",
      squad != nullptr && squad->FindMember(user.character_id()) != nullptr);
  SetSquadInteger(state, "channel", channel.value_or(0));
  SetSquadBoolean(state, "onChannel", squads.OnEventChannel(event));
  return 1;
}

// Nil when the user now leads the event's squad, else the refusal word
LONEMS_SCRIPT_METHOD(User, squadCreate, "(self, event: string) -> string?") {
  const user::User& user = ResolveUser(self, args.state());
  const SquadEvent& event = CheckSquadEvent(args, 1);
  return ReturnSquadRefusal(args,
                            CheckSquadRegistry(args, user).Create(user, event));
}

// Nil when the user joined the event's squad, else the refusal word
LONEMS_SCRIPT_METHOD(User, squadJoin, "(self, event: string) -> string?") {
  const user::User& user = ResolveUser(self, args.state());
  const SquadEvent& event = CheckSquadEvent(args, 1);
  return ReturnSquadRefusal(args,
                            CheckSquadRegistry(args, user).Join(user, event));
}

// The leader's leave disbands a squad still registering
LONEMS_SCRIPT_METHOD(User, squadLeave, "(self, event: string) -> boolean") {
  const user::User& user = ResolveUser(self, args.state());
  const SquadEvent& event = CheckSquadEvent(args, 1);
  server::SquadRegistry& squads = CheckSquadRegistry(args, user);
  const server::Squad* squad = squads.Find(event.name);
  if (squad == nullptr || squad->FindMember(user.character_id()) == nullptr) {
    return args.Return(false);
  }
  squads.Leave(user.character_id(), event.name);
  return args.Return(true);
}

LONEMS_SCRIPT_METHOD(User, squadRemove,
                     "(self, event: string, name: string) -> boolean") {
  const user::User& user = ResolveUser(self, args.state());
  const SquadEvent& event = CheckSquadEvent(args, 1);
  const std::string_view name = args.CheckString(2);
  return args.Return(
      CheckSquadRegistry(args, user).Remove(user, event.name, name));
}

// Ends the talk with the squad's entry. A refusal returns its word instead
LONEMS_SCRIPT_METHOD(User, squadStart, "(self, event: string) -> string") {
  const user::User& user = ResolveUser(self, args.state());
  const SquadEvent& event = CheckSquadEvent(args, 1);
  if (const std::optional<server::SquadRefusal> refused =
          CheckSquadRegistry(args, user).CheckStart(user, event)) {
    return args.Return(server::SquadRefusalName(*refused));
  }
  return ScriptEngine::From(args.state())
      .End(args.state(),
           EventStartAction{
               .name = event.name, .field_id = std::nullopt, .squad = true});
}

}  // namespace lonems::script
