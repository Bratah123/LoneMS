#include <lua.h>
#include <lualib.h>

#include "script/binding/binding.h"
#include "script/binding/field.h"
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

}  // namespace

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
