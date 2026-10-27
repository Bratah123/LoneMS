#include <lua.h>
#include <lualib.h>

#include "script/binding/binding.h"
#include "script/binding/field.h"
#include "script/binding/portal.h"
#include "wz/field_info.h"

namespace lonems::script {

namespace {

const wz::Portal& Resolve(const Portal& self, const ScriptArgs& args) {
  if (self.portal == nullptr) {
    luaL_error(args.state(), "portal has no data");
  }
  return *self.portal;
}

}  // namespace

LONEMS_SCRIPT_PROPERTY(Portal, id, "number") {
  return args.Return(Resolve(self, args).sn);
}

LONEMS_SCRIPT_PROPERTY(Portal, name, "string") {
  return args.Return(Resolve(self, args).name);
}

LONEMS_SCRIPT_PROPERTY(Portal, type, "number") {
  return args.Return(Resolve(self, args).type);
}

LONEMS_SCRIPT_PROPERTY(Portal, x, "number") {
  return args.Return(Resolve(self, args).x);
}

LONEMS_SCRIPT_PROPERTY(Portal, y, "number") {
  return args.Return(Resolve(self, args).y);
}

LONEMS_SCRIPT_PROPERTY(Portal, targetField, "number") {
  return args.Return(Resolve(self, args).target_field);
}

LONEMS_SCRIPT_PROPERTY(Portal, targetName, "string") {
  return args.Return(Resolve(self, args).target_name);
}

LONEMS_SCRIPT_PROPERTY(Portal, script, "string") {
  return args.Return(Resolve(self, args).script);
}

LONEMS_SCRIPT_PROPERTY(Portal, field, "Field") {
  return args.ReturnObject(Field{.field_id = self.field_id});
}

}  // namespace lonems::script
