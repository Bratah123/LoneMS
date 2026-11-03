#include "script/binding/binding.h"

#include <lua.h>
#include <lualib.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace lonems::script {

namespace {

std::vector<std::string_view>& AtomNames() {
  static std::vector<std::string_view> names;
  return names;
}

void FillDispatch(const std::vector<ScriptMember>& members,
                  std::vector<ScriptFunction>& by_atom) {
  by_atom.assign(AtomNames().size(), nullptr);
  for (const ScriptMember& member : members) {
    const auto found = std::ranges::lower_bound(AtomNames(), member.name);
    by_atom[static_cast<size_t>(found - AtomNames().begin())] = member.function;
  }
}

std::optional<int32_t> ToInt32(const double value) {
  if (!std::isfinite(value) || std::trunc(value) != value ||
      value < std::numeric_limits<int32_t>::min() ||
      value > std::numeric_limits<int32_t>::max()) {
    return std::nullopt;
  }
  return static_cast<int32_t>(value);
}

// Bounds the C++ copy of a list, which the VM memory cap does not cover
constexpr int kMaxStringListLength = 1024;

// A Luau number holds every integer up to 2^53 exactly
constexpr double kMaxExactInteger = 9'007'199'254'740'992.0;

std::optional<int64_t> ToInt64(const double value) {
  if (!std::isfinite(value) || std::trunc(value) != value ||
      value < -kMaxExactInteger || value > kMaxExactInteger) {
    return std::nullopt;
  }
  return static_cast<int64_t>(value);
}

}  // namespace

std::vector<ScriptClass*>& ScriptClasses() {
  static std::vector<ScriptClass*> classes;
  return classes;
}

std::vector<ScriptMember>& ScriptGlobalFunctions() {
  static std::vector<ScriptMember> functions;
  return functions;
}

bool RegisterGlobalFunction(const std::string_view name,
                            const std::string_view signature,
                            const ScriptFunction function) {
  ScriptGlobalFunctions().push_back(
      {.name = name, .signature = signature, .function = function});
  return true;
}

std::span<const std::string_view> ScriptAtomNames() { return AtomNames(); }

void FinalizeScriptBindings() {
  static std::once_flag once;
  std::call_once(once, [] {
    std::vector<std::string_view>& names = AtomNames();
    for (const ScriptClass* script_class : ScriptClasses()) {
      for (const ScriptMember& member : script_class->methods) {
        names.push_back(member.name);
      }
      for (const ScriptMember& member : script_class->properties) {
        names.push_back(member.name);
      }
    }
    std::ranges::sort(names);
    const auto duplicates = std::ranges::unique(names);
    names.erase(duplicates.begin(), duplicates.end());
    for (ScriptClass* script_class : ScriptClasses()) {
      FillDispatch(script_class->methods, script_class->method_by_atom);
      FillDispatch(script_class->properties, script_class->property_by_atom);
    }
  });
}

int16_t ScriptAtom(const char* text, const size_t length) {
  const std::string_view name(text, length);
  const std::vector<std::string_view>& names = AtomNames();
  const auto found = std::ranges::lower_bound(names, name);
  if (found == names.end() || *found != name) {
    return -1;
  }
  return static_cast<int16_t>(found - names.begin());
}

void* CheckObjectStorage(lua_State* state, const int index,
                         const ScriptObjectTag tag,
                         const std::string_view class_name) {
  void* storage = lua_touserdatatagged(state, index, static_cast<int>(tag));
  if (storage == nullptr) {
    luaL_typeerror(state, index, std::string(class_name).c_str());
  }
  return storage;
}

int32_t ScriptArgs::CheckInt(const int index) const {
  const std::optional<int32_t> value =
      ToInt32(luaL_checknumber(state_, StackIndex(index)));
  if (!value) {
    luaL_argerror(state_, StackIndex(index), "integer expected");
  }
  return *value;
}

int32_t ScriptArgs::OptInt(const int index, const int32_t fallback) const {
  if (lua_isnoneornil(state_, StackIndex(index))) {
    return fallback;
  }
  return CheckInt(index);
}

int64_t ScriptArgs::CheckInt64(const int index) const {
  const std::optional<int64_t> value =
      ToInt64(luaL_checknumber(state_, StackIndex(index)));
  if (!value) {
    luaL_argerror(state_, StackIndex(index), "integer expected");
  }
  return *value;
}

bool ScriptArgs::OptBool(const int index, const bool fallback) const {
  const int stack_index = StackIndex(index);
  if (lua_isnoneornil(state_, stack_index)) {
    return fallback;
  }
  luaL_checktype(state_, stack_index, LUA_TBOOLEAN);
  return lua_toboolean(state_, stack_index) != 0;
}

std::string_view ScriptArgs::CheckString(const int index) const {
  size_t length = 0;
  const char* text = luaL_checklstring(state_, StackIndex(index), &length);
  return {text, length};
}

std::optional<std::string_view> ScriptArgs::OptString(const int index) const {
  if (lua_isnoneornil(state_, StackIndex(index))) {
    return std::nullopt;
  }
  return CheckString(index);
}

std::vector<std::string_view> ScriptArgs::CheckStringList(
    const int index) const {
  const int stack_index = StackIndex(index);
  luaL_checktype(state_, stack_index, LUA_TTABLE);
  const int count = lua_objlen(state_, stack_index);
  if (count > kMaxStringListLength) {
    luaL_argerror(state_, stack_index, "list is too long");
  }
  std::vector<std::string_view> values;
  values.reserve(static_cast<size_t>(count));
  for (int i = 1; i <= count; ++i) {
    lua_rawgeti(state_, stack_index, i);
    size_t length = 0;
    const char* text = lua_tolstring(state_, -1, &length);
    if (text == nullptr || lua_type(state_, -1) != LUA_TSTRING) {
      luaL_argerror(state_, stack_index, "list of strings expected");
    }
    values.emplace_back(text, length);
    lua_pop(state_, 1);
  }
  return values;
}

std::vector<int32_t> ScriptArgs::CheckIntList(const int index,
                                              const size_t max_count) const {
  const int stack_index = StackIndex(index);
  luaL_checktype(state_, stack_index, LUA_TTABLE);
  const size_t count =
      std::min(static_cast<size_t>(lua_objlen(state_, stack_index)), max_count);
  std::vector<int32_t> values;
  values.reserve(count);
  for (size_t i = 1; i <= count; ++i) {
    lua_rawgeti(state_, stack_index, static_cast<int>(i));
    const std::optional<int32_t> value = lua_type(state_, -1) == LUA_TNUMBER
                                             ? ToInt32(lua_tonumber(state_, -1))
                                             : std::nullopt;
    if (!value) {
      luaL_argerror(state_, stack_index, "list of integers expected");
    }
    values.push_back(*value);
    lua_pop(state_, 1);
  }
  return values;
}

bool ScriptArgs::IsTable(const int index) const {
  return lua_istable(state_, StackIndex(index));
}

bool ScriptArgs::IsString(const int index) const {
  return lua_type(state_, StackIndex(index)) == LUA_TSTRING;
}

bool ScriptArgs::IsNone(const int index) const {
  return lua_isnoneornil(state_, StackIndex(index));
}

std::optional<bool> ScriptArgs::OptTableBool(const int index,
                                             const char* field) const {
  const int stack_index = StackIndex(index);
  if (!lua_istable(state_, stack_index)) {
    return std::nullopt;
  }
  lua_getfield(state_, stack_index, field);
  std::optional<bool> value;
  if (lua_isboolean(state_, -1)) {
    value = lua_toboolean(state_, -1) != 0;
  } else if (!lua_isnil(state_, -1)) {
    luaL_argerror(state_, stack_index, field);
  }
  lua_pop(state_, 1);
  return value;
}

std::optional<int32_t> ScriptArgs::OptTableInt(const int index,
                                               const char* field) const {
  const int stack_index = StackIndex(index);
  if (!lua_istable(state_, stack_index)) {
    return std::nullopt;
  }
  lua_getfield(state_, stack_index, field);
  std::optional<int32_t> value;
  if (lua_isnumber(state_, -1) != 0) {
    value = ToInt32(lua_tonumber(state_, -1));
  }
  const bool invalid = !lua_isnil(state_, -1) && !value;
  lua_pop(state_, 1);
  if (invalid) {
    luaL_argerror(state_, stack_index, field);
  }
  return value;
}

int ScriptArgs::Return(const bool value) const {
  lua_pushboolean(state_, value ? 1 : 0);
  return 1;
}

int ScriptArgs::Return(const int32_t value) const {
  lua_pushinteger(state_, value);
  return 1;
}

int ScriptArgs::Return(const int64_t value) const {
  lua_pushnumber(state_, static_cast<double>(value));
  return 1;
}

int ScriptArgs::Return(const std::string_view value) const {
  lua_pushlstring(state_, value.empty() ? "" : value.data(), value.size());
  return 1;
}

}  // namespace lonems::script
