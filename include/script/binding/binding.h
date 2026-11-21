#ifndef LONEMS_SCRIPT_BINDING_BINDING_H_
#define LONEMS_SCRIPT_BINDING_BINDING_H_

#include <lua.h>

#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace lonems::script {

enum class ScriptObjectTag : uint8_t {
  kNpc = 1,
  kUser = 2,
  kQuest = 3,
  kPortal = 4,
  kItem = 5,
  kReactor = 6,
  kField = 7,
  kInstance = 8,
  kPartyQuest = 9,
  kTheSeed = 10,
};

using ScriptFunction = int (*)(lua_State*);

struct ScriptMember {
  std::string_view name;
  std::string_view signature;
  ScriptFunction function = nullptr;
};

struct ScriptClass {
  std::string_view name;
  ScriptObjectTag tag = ScriptObjectTag::kNpc;
  std::vector<ScriptMember> methods;
  std::vector<ScriptMember> properties;
  std::vector<ScriptFunction> method_by_atom;
  std::vector<ScriptFunction> property_by_atom;
};

template <typename T>
concept ScriptObject = requires {
  { T::kScriptClass } -> std::convertible_to<std::string_view>;
  { T::kScriptTag } -> std::convertible_to<ScriptObjectTag>;
} && std::is_trivially_destructible_v<T>;

std::vector<ScriptClass*>& ScriptClasses();
std::vector<ScriptMember>& ScriptGlobalFunctions();

template <ScriptObject T>
ScriptClass& ScriptClassOf() {
  static ScriptClass* const script_class = [] {
    static ScriptClass value{.name = T::kScriptClass,
                             .tag = T::kScriptTag,
                             .methods = {},
                             .properties = {},
                             .method_by_atom = {},
                             .property_by_atom = {}};
    ScriptClasses().push_back(&value);
    return &value;
  }();
  return *script_class;
}

template <ScriptObject T>
bool RegisterMethod(const std::string_view name,
                    const std::string_view signature,
                    const ScriptFunction function) {
  ScriptClassOf<T>().methods.push_back(
      {.name = name, .signature = signature, .function = function});
  return true;
}

template <ScriptObject T>
bool RegisterProperty(const std::string_view name, const std::string_view type,
                      const ScriptFunction function) {
  ScriptClassOf<T>().properties.push_back(
      {.name = name, .signature = type, .function = function});
  return true;
}

bool RegisterGlobalFunction(std::string_view name, std::string_view signature,
                            ScriptFunction function);

[[nodiscard]] std::span<const std::string_view> ScriptAtomNames();

void FinalizeScriptBindings();

int16_t ScriptAtom(const char* text, size_t length);

void* CheckObjectStorage(lua_State* state, int index, ScriptObjectTag tag,
                         std::string_view class_name);

template <ScriptObject T>
T& CheckObject(lua_State* state, const int index) {
  return *static_cast<T*>(
      CheckObjectStorage(state, index, T::kScriptTag, T::kScriptClass));
}

template <ScriptObject T>
void PushObject(lua_State* state, const T& value) {
  void* storage = lua_newuserdatataggedwithmetatable(
      state, sizeof(T), static_cast<int>(T::kScriptTag));
  new (storage) T(value);
}

class ScriptArgs {
 public:
  ScriptArgs(lua_State* state, const int first_index)
      : state_(state), offset_(first_index) {}

  [[nodiscard]] lua_State* state() const { return state_; }

  [[nodiscard]] int32_t CheckInt(int index) const;
  [[nodiscard]] int32_t OptInt(int index, int32_t fallback) const;
  [[nodiscard]] int64_t CheckInt64(int index) const;
  [[nodiscard]] bool OptBool(int index, bool fallback) const;
  [[nodiscard]] std::string_view CheckString(int index) const;
  [[nodiscard]] std::optional<std::string_view> OptString(int index) const;
  [[nodiscard]] std::vector<std::string_view> CheckStringList(int index) const;
  [[nodiscard]] std::vector<int32_t> CheckIntList(int index,
                                                  size_t max_count) const;
  [[nodiscard]] bool IsTable(int index) const;
  [[nodiscard]] bool IsString(int index) const;
  [[nodiscard]] bool IsNone(int index) const;
  [[nodiscard]] std::optional<bool> OptTableBool(int index,
                                                 const char* field) const;
  [[nodiscard]] std::optional<int32_t> OptTableInt(int index,
                                                   const char* field) const;

  // The Lua stack index of script argument index, for raw table walks
  [[nodiscard]] int stack_index(const int index) const {
    return StackIndex(index);
  }

  [[nodiscard]] static int Return() { return 0; }
  [[nodiscard]] int Return(bool value) const;
  [[nodiscard]] int Return(int32_t value) const;
  [[nodiscard]] int Return(int64_t value) const;
  [[nodiscard]] int Return(std::string_view value) const;
  template <ScriptObject T>
  [[nodiscard]] int ReturnObject(const T& value) const {
    PushObject(state_, value);
    return 1;
  }

 private:
  [[nodiscard]] int StackIndex(const int index) const {
    return index + offset_;
  }

  lua_State* state_;
  int offset_;
};

}  // namespace lonems::script

#define LONEMS_SCRIPT_CONCAT_INNER(a, b) a##b
#define LONEMS_SCRIPT_CONCAT(a, b) LONEMS_SCRIPT_CONCAT_INNER(a, b)

#define LONEMS_SCRIPT_MEMBER_IMPL(Object, Register, member, signature, id)     \
  static int id(const Object& self, const ::lonems::script::ScriptArgs& args); \
  [[maybe_unused]] static const bool LONEMS_SCRIPT_CONCAT(id, Registered) =    \
      ::lonems::script::Register<Object>(                                      \
          #member, signature, [](lua_State* state) -> int {                    \
            const ::lonems::script::ScriptArgs args(state, 1);                 \
            return id(::lonems::script::CheckObject<Object>(state, 1), args);  \
          });                                                                  \
  static int id([[maybe_unused]] const Object& self,                           \
                [[maybe_unused]] const ::lonems::script::ScriptArgs& args)

#define LONEMS_SCRIPT_METHOD(Object, method, signature)                \
  LONEMS_SCRIPT_MEMBER_IMPL(Object, RegisterMethod, method, signature, \
                            LONEMS_SCRIPT_CONCAT(ScriptMethod, __COUNTER__))

#define LONEMS_SCRIPT_PROPERTY(Object, property, type)                \
  LONEMS_SCRIPT_MEMBER_IMPL(Object, RegisterProperty, property, type, \
                            LONEMS_SCRIPT_CONCAT(ScriptProperty, __COUNTER__))

#define LONEMS_SCRIPT_FUNCTION_IMPL(function, signature, id)                \
  static int id(const ::lonems::script::ScriptArgs& args);                  \
  [[maybe_unused]] static const bool LONEMS_SCRIPT_CONCAT(id, Registered) = \
      ::lonems::script::RegisterGlobalFunction(                             \
          #function, signature, [](lua_State* state) -> int {               \
            const ::lonems::script::ScriptArgs args(state, 0);              \
            return id(args);                                                \
          });                                                               \
  static int id([[maybe_unused]] const ::lonems::script::ScriptArgs& args)

#define LONEMS_SCRIPT_FUNCTION(function, signature) \
  LONEMS_SCRIPT_FUNCTION_IMPL(                      \
      function, signature, LONEMS_SCRIPT_CONCAT(ScriptFunction, __COUNTER__))

#endif  // LONEMS_SCRIPT_BINDING_BINDING_H_
