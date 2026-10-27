#ifndef LONEMS_SCRIPT_BINDING_USER_H_
#define LONEMS_SCRIPT_BINDING_USER_H_

#include <lua.h>

#include <cstdint>
#include <string_view>

#include "script/binding/binding.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::script {

struct User {
  static constexpr std::string_view kScriptClass = "User";
  static constexpr ScriptObjectTag kScriptTag = ScriptObjectTag::kUser;

  uint32_t character_id = 0;
};

[[nodiscard]] user::User& ConversationUser(lua_State* state);
[[nodiscard]] user::User& ResolveUser(const User& self, lua_State* state);

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_BINDING_USER_H_
