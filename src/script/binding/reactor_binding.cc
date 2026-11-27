#include <lua.h>
#include <lualib.h>

#include <cstdint>

#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/pool/reactor_pool.h"
#include "script/binding/binding.h"
#include "script/binding/reactor.h"
#include "script/binding/user.h"
#include "script/conversation.h"
#include "user/user.h"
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

game::field::Field& ResolveReactorField(const Reactor& self,
                                        const ScriptArgs& args) {
  const Conversation* conversation = RunningConversation(args.state());
  game::field::Field* field =
      conversation != nullptr && conversation->user != nullptr
          ? conversation->user->field()
          : nullptr;
  const bool wants_other_field =
      self.field_id != 0 &&
      (field == nullptr || field->field_id() != self.field_id);
  if (wants_other_field) {
    field = conversation != nullptr && conversation->instance != nullptr
                ? conversation->instance->FindField(self.field_id)
                : nullptr;
  }
  if (field == nullptr) {
    luaL_error(args.state(), "reactor %u has no field to look in",
               self.object_id);
  }
  return *field;
}

const game::field::Reactor* FindLiveScriptReactor(const Reactor& self,
                                                  const ScriptArgs& args) {
  const game::field::Reactor* reactor =
      ResolveReactorField(self, args).reactor_pool().Find(self.object_id);
  if (reactor == nullptr ||
      reactor->reactor_template->template_id() != self.template_id) {
    return nullptr;
  }
  return reactor;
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

LONEMS_SCRIPT_PROPERTY(Reactor, x, "number") { return args.Return(self.x); }

LONEMS_SCRIPT_PROPERTY(Reactor, y, "number") { return args.Return(self.y); }

LONEMS_SCRIPT_PROPERTY(Reactor, state, "number?") {
  const game::field::Reactor* reactor = FindLiveScriptReactor(self, args);
  if (reactor == nullptr) {
    lua_pushnil(args.state());
    return 1;
  }
  return args.Return(reactor->state);
}

// Drops an item where the reactor stood, owned by the user. False: not made
LONEMS_SCRIPT_METHOD(Reactor, dropItem,
                     "(self, itemId: number, count: number?) -> boolean") {
  const int32_t item_id = args.CheckInt(1);
  const int32_t count = args.OptInt(2, 1);
  if (count < 1) {
    luaL_argerror(args.state(), 3, "count must be at least 1");
  }
  user::User& user = ConversationUser(args.state());
  game::field::Field* field = user.field();
  if (field == nullptr) {
    luaL_error(args.state(), "the user is not in a field");
  }
  return args.Return(field
                         ->DropReactorItem(item_id, count, self.x, self.y,
                                           self.object_id, user.character_id(),
                                           game::field::FieldClock::now())
                         .has_value());
}

}  // namespace lonems::script
