#include <lua.h>
#include <lualib.h>

#include "net/client_socket.h"
#include "net/packets/field/field_packet.h"
#include "script/binding/binding.h"
#include "script/binding/field.h"
#include "script/binding/portal.h"
#include "script/binding/user.h"
#include "user/user.h"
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

LONEMS_SCRIPT_METHOD(Portal, refuse, "(self) -> ()") {
  static_cast<void>(Resolve(self, args));
  ConversationUser(args.state())
      .socket()
      .SendPacket(net::packets::field::TransferFieldReqIgnored(
          net::packets::field::TransferFieldReqIgnoredCode::kPortalClosed));
  return ScriptArgs::Return();
}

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
