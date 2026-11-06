#include "script/script_vm.h"

#include <lua.h>
#include <lualib.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <utility>

#include "script/binding/binding.h"

namespace lonems::script {

namespace {

constexpr uint32_t kInterruptClockStride = 64;

int Namecall(lua_State* state) {
  const auto* script_class = static_cast<const ScriptClass*>(
      lua_tolightuserdata(state, lua_upvalueindex(1)));
  int atom = -1;
  const char* name = lua_namecallatom(state, &atom);
  if (atom >= 0 &&
      static_cast<size_t>(atom) < script_class->method_by_atom.size()) {
    if (const ScriptFunction method =
            script_class->method_by_atom[static_cast<size_t>(atom)]) {
      return method(state);
    }
  }
  luaL_error(state, "%s has no method '%s'",
             std::string(script_class->name).c_str(),
             name != nullptr ? name : "?");
}

int Index(lua_State* state) {
  const auto* script_class = static_cast<const ScriptClass*>(
      lua_tolightuserdata(state, lua_upvalueindex(1)));
  int atom = -1;
  const char* name = lua_tostringatom(state, 2, &atom);
  if (atom >= 0 &&
      static_cast<size_t>(atom) < script_class->property_by_atom.size()) {
    if (const ScriptFunction property =
            script_class->property_by_atom[static_cast<size_t>(atom)]) {
      return property(state);
    }
  }
  luaL_error(state, "%s has no property '%s'",
             std::string(script_class->name).c_str(),
             name != nullptr ? name : "?");
}

void RegisterClassMetatables(lua_State* state) {
  for (ScriptClass* script_class : ScriptClasses()) {
    const std::string name(script_class->name);
    lua_createtable(state, 0, 4);
    lua_pushlightuserdata(state, script_class);
    lua_pushcclosure(state, Namecall, "__namecall", 1);
    lua_setfield(state, -2, "__namecall");
    lua_pushlightuserdata(state, script_class);
    lua_pushcclosure(state, Index, "__index", 1);
    lua_setfield(state, -2, "__index");
    lua_pushstring(state, name.c_str());
    lua_setfield(state, -2, "__type");
    lua_pushstring(state, name.c_str());
    lua_setfield(state, -2, "__metatable");
    lua_setreadonly(state, -1, 1);
    lua_setuserdatametatable(state, std::to_underlying(script_class->tag));
  }
}

void RegisterGlobalFunctions(lua_State* state) {
  for (const ScriptMember& function : ScriptGlobalFunctions()) {
    const std::string name(function.name);
    lua_pushcfunction(state, function.function, name.c_str());
    lua_setglobal(state, name.c_str());
  }
}

}  // namespace

ScriptVm::ScriptVm(const size_t memory_limit,
                   const std::chrono::nanoseconds resume_budget)
    : memory_limit_(memory_limit),
      resume_budget_(resume_budget),
      state_(lua_newstate(Allocate, this)) {
  if (state_ == nullptr) {
    throw std::bad_alloc();
  }
  std::unique_ptr<lua_State, decltype(&lua_close)> state_guard(state_,
                                                               lua_close);
  FinalizeScriptBindings();
  lua_setthreaddata(state_, this);
  lua_Callbacks* callbacks = lua_callbacks(state_);
  callbacks->useratom = [](lua_State*, const char* text, const size_t length) {
    return ScriptAtom(text, length);
  };
  callbacks->interrupt = Interrupt;
  luaL_openlibs(state_);
  RegisterClassMetatables(state_);
  RegisterGlobalFunctions(state_);
  state_ = state_guard.release();
}

ScriptVm::~ScriptVm() {
  if (state_ != nullptr) {
    lua_close(state_);
  }
}

void ScriptVm::Sandbox() { luaL_sandbox(state_); }

void ScriptVm::BeginResume() {
  interrupt_count_ = 0;
  resume_deadline_ = std::chrono::steady_clock::now() + resume_budget_;
}

void ScriptVm::EndResume() {
  resume_deadline_ = std::chrono::steady_clock::time_point::max();
}

ScriptVm& ScriptVm::From(lua_State* state) {
  return *static_cast<ScriptVm*>(lua_getthreaddata(lua_mainthread(state)));
}

void* ScriptVm::Allocate(void* user_data, void* block, const size_t old_size,
                         const size_t new_size) {
  auto* vm = static_cast<ScriptVm*>(user_data);
  if (new_size == 0) {
    ::operator delete(block);
    vm->memory_used_ -= old_size;
    return nullptr;
  }
  if (new_size > old_size &&
      vm->memory_used_ - old_size + new_size > vm->memory_limit_) {
    return nullptr;
  }
  void* resized = ::operator new(new_size, std::nothrow);
  if (resized == nullptr) {
    return nullptr;
  }
  if (block != nullptr) {
    std::memcpy(resized, block, std::min(old_size, new_size));
    ::operator delete(block);
  }
  vm->memory_used_ = vm->memory_used_ - old_size + new_size;
  return resized;
}

// Only safepoints outside the GC may raise. The clock is read every 64th call
void ScriptVm::Interrupt(lua_State* state, const int gc) {
  if (gc >= 0) {
    return;
  }
  ScriptVm& vm = From(state);
  if (++vm.interrupt_count_ % kInterruptClockStride != 0 ||
      std::chrono::steady_clock::now() < vm.resume_deadline_) {
    return;
  }
  vm.resume_deadline_ = std::chrono::steady_clock::time_point::max();
  luaL_error(state, "script exceeded its time budget");
}

}  // namespace lonems::script
