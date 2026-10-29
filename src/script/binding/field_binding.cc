#include <lua.h>
#include <lualib.h>

#include <cstdint>
#include <optional>

#include "game/field/field.h"
#include "script/binding/binding.h"
#include "script/binding/field.h"
#include "script/binding/spawn.h"
#include "script/conversation.h"
#include "user/user.h"
#include "wz/field_info.h"
#include "wz/string_info.h"

namespace lonems::script {

namespace {

const wz::FieldTemplate& Resolve(const Field& self, const ScriptArgs& args) {
  const wz::FieldTemplate* field = wz::FieldInfo::Get().GetField(self.field_id);
  if (field == nullptr) {
    luaL_error(args.state(), "field %d has no data", self.field_id);
  }
  return *field;
}

// The live field of the conversation's user, when it is this one
game::field::Field& ResolveLive(const Field& self, const ScriptArgs& args) {
  const Conversation* conversation = RunningConversation(args.state());
  game::field::Field* field =
      conversation != nullptr && conversation->user != nullptr
          ? conversation->user->field()
          : nullptr;
  if (field == nullptr || field->field_id() != self.field_id) {
    luaL_error(args.state(), "the user is not in field %d", self.field_id);
  }
  return *field;
}

}  // namespace

// Mobs that never respawn, gone with the field. Returns their object ids
LONEMS_SCRIPT_METHOD(Field, spawnMobs,
                     "(self, mobId: number, x: number, y: number, count: "
                     "number?) -> { number }") {
  return PushSpawnedMobs(args, ResolveLive(self, args), args.CheckInt(1),
                         args.CheckInt(2), args.CheckInt(3), args.OptInt(4, 1),
                         5);
}

LONEMS_SCRIPT_METHOD(Field, mobCount, "(self, mobId: number?) -> number") {
  return args.Return(static_cast<int64_t>(
      ResolveLive(self, args).CountMobs(args.OptInt(1, 0))));
}

LONEMS_SCRIPT_PROPERTY(Field, id, "number") {
  return args.Return(self.field_id);
}

LONEMS_SCRIPT_PROPERTY(Field, name, "string") {
  return args.Return(wz::StringInfo::Get().GetMapName(self.field_id));
}

LONEMS_SCRIPT_PROPERTY(Field, returnMap, "number") {
  return args.Return(Resolve(self, args).return_map());
}

LONEMS_SCRIPT_PROPERTY(Field, forcedReturn, "number") {
  return args.Return(Resolve(self, args).forced_return());
}

LONEMS_SCRIPT_PROPERTY(Field, fieldLimit, "number") {
  return args.Return(Resolve(self, args).field_limit());
}

LONEMS_SCRIPT_PROPERTY(Field, town, "boolean") {
  return args.Return(Resolve(self, args).town() != 0);
}

}  // namespace lonems::script
