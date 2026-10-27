#include <lua.h>
#include <lualib.h>

#include "script/binding/binding.h"
#include "script/binding/reactor.h"
#include "wz/reactor_info.h"

namespace lonems::script {

namespace {

const wz::ReactorTemplate& Resolve(const Reactor& self,
                                   const ScriptArgs& args) {
  const wz::ReactorTemplate* reactor =
      wz::ReactorInfo::Get().GetReactorTemplate(self.template_id);
  if (reactor == nullptr) {
    luaL_error(args.state(), "reactor %d has no data", self.template_id);
  }
  return *reactor;
}

}  // namespace

LONEMS_SCRIPT_PROPERTY(Reactor, id, "number") {
  return args.Return(self.template_id);
}

LONEMS_SCRIPT_PROPERTY(Reactor, name, "string") {
  return args.Return(Resolve(self, args).name());
}

LONEMS_SCRIPT_PROPERTY(Reactor, action, "string") {
  return args.Return(Resolve(self, args).action());
}

LONEMS_SCRIPT_PROPERTY(Reactor, quest, "number") {
  return args.Return(Resolve(self, args).quest());
}

}  // namespace lonems::script
