#include <lua.h>
#include <lualib.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>

#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/side_scroll_fly_shooting/side_scroll_fly_shooting.h"
#include "script/binding/binding.h"
#include "script/binding/instance.h"
#include "script/binding/user.h"
#include "script/conversation.h"
#include "user/user.h"

namespace lonems::script {

namespace {

constexpr int32_t kDefaultShooterBatteryCharges = 1;

struct ShooterOfUser {
  user::User* user = nullptr;
  game::field::Field* field = nullptr;
  game::field::SideScrollFlyShooting* shooting = nullptr;

  [[nodiscard]] bool found() const { return shooting != nullptr; }
};

[[nodiscard]] ShooterOfUser FindShooterOfUser(user::User& user) {
  game::field::Field* field = user.field();
  return ShooterOfUser{
      .user = &user,
      .field = field,
      .shooting =
          field != nullptr ? field->side_scroll_fly_shooting() : nullptr};
}

[[nodiscard]] game::field::FieldInstance& ResolveShooterInstance(
    const Instance& self, const ScriptArgs& args) {
  const Conversation* conversation = RunningConversation(args.state());
  if (conversation == nullptr || conversation->instance == nullptr ||
      conversation->instance->id() != self.instance_id) {
    luaL_error(args.state(), "instance %u is not running this hook",
               self.instance_id);
  }
  return *conversation->instance;
}

[[nodiscard]] ShooterOfUser FindShooterOfMember(const Instance& self,
                                                const ScriptArgs& args) {
  game::field::FieldInstance& instance = ResolveShooterInstance(self, args);
  const int64_t character_id = args.CheckInt64(1);
  if (!std::in_range<uint32_t>(character_id)) {
    luaL_argerror(args.state(), args.stack_index(1),
                  "character id out of range");
  }
  user::User* member =
      instance.FindUser(static_cast<uint32_t>(character_id));
  if (member == nullptr || member->field() == nullptr ||
      member->field()->instance() != &instance) {
    return ShooterOfUser{};
  }
  return FindShooterOfUser(*member);
}

[[nodiscard]] int32_t CheckShooterRange(const ScriptArgs& args,
                                        const int index, const int32_t value,
                                        const int32_t low, const int32_t high,
                                        const char* message) {
  if (value < low || value > high) {
    luaL_argerror(args.state(), args.stack_index(index), message);
  }
  return value;
}

int ShooterReady(const ScriptArgs& args, const ShooterOfUser& shooter,
                 const int first) {
  const int32_t stage =
      CheckShooterRange(args, first, args.CheckInt(first), 1,
                        game::field::kMaxShooterStage, "stage is 1 to 99");
  const bool boss = args.OptBool(first + 1, false);
  return args.Return(shooter.found() &&
                     shooter.shooting->Ready(*shooter.user, stage, boss));
}

int ShooterClear(const ScriptArgs& args, const ShooterOfUser& shooter) {
  return args.Return(shooter.found() &&
                     shooter.shooting->Clear(*shooter.user));
}

int ShooterFail(const ScriptArgs& args, const ShooterOfUser& shooter) {
  return args.Return(shooter.found() && shooter.shooting->Fail(*shooter.user));
}

int ShooterAddBattery(const ScriptArgs& args, const ShooterOfUser& shooter,
                      const int first) {
  const int32_t kind = CheckShooterRange(
      args, first, args.CheckInt(first), 0,
      static_cast<int32_t>(game::field::kShooterBatteryCount) - 1,
      "kind is 0 (Shield Attack), 1 (Erase All) or 2 (Dark Sight)");
  const int32_t charges = CheckShooterRange(
      args, first + 1, args.OptInt(first + 1, kDefaultShooterBatteryCharges),
      1, game::field::kShooterBatteryFullCharges, "charges is 1 to 4");
  return args.Return(
      shooter.found() &&
      shooter.shooting->AddBattery(
          *shooter.field, *shooter.user,
          static_cast<game::field::ShooterBattery>(kind), charges));
}

int ShooterLevelUp(const ScriptArgs& args, const ShooterOfUser& shooter) {
  return args.Return(shooter.found() &&
                     shooter.shooting->LevelUp(*shooter.field, *shooter.user));
}

int ShooterAddHeart(const ScriptArgs& args, const ShooterOfUser& shooter) {
  return args.Return(shooter.found() && shooter.shooting->AddHeart(
                                            *shooter.field, *shooter.user));
}

int ShooterState(const ScriptArgs& args, const ShooterOfUser& shooter) {
  const std::optional<game::field::ShooterStatus> status =
      shooter.found()
          ? shooter.shooting->Status(shooter.user->character_id())
          : std::nullopt;
  if (!status) {
    return 0;
  }
  lua_State* state = args.state();
  lua_createtable(state, 0, 3);
  lua_pushinteger(state, status->hearts);
  lua_setfield(state, -2, "hearts");
  lua_pushinteger(state, status->level);
  lua_setfield(state, -2, "level");
  lua_pushinteger(state, status->stage);
  lua_setfield(state, -2, "stage");
  return 1;
}

int ShooterEnd(const ShooterOfUser& shooter) {
  if (shooter.found()) {
    shooter.shooting->End(*shooter.user);
  }
  return ScriptArgs::Return();
}

}

LONEMS_SCRIPT_METHOD(
    User, shooterBegin,
    "(self, options: { hearts: number?, maxHearts: number? }?) -> boolean") {
  game::field::ShooterStart start;
  if (args.IsTable(1)) {
    start.max_hearts = CheckShooterRange(
        args, 1,
        args.OptTableInt(1, "maxHearts")
            .value_or(game::field::kShooterMaxHearts),
        1, game::field::kShooterMaxHearts, "maxHearts is 1 to 5");
    start.hearts = CheckShooterRange(
        args, 1,
        args.OptTableInt(1, "hearts")
            .value_or(
                std::min(game::field::kShooterStartHearts, start.max_hearts)),
        1, start.max_hearts, "hearts is 1 to maxHearts");
  }
  const ShooterOfUser shooter =
      FindShooterOfUser(ResolveUser(self, args.state()));
  return args.Return(shooter.found() &&
                     shooter.shooting->Begin(*shooter.field, *shooter.user,
                                             start));
}

LONEMS_SCRIPT_METHOD(User, shooterReady,
                     "(self, stage: number, boss: boolean) -> boolean") {
  return ShooterReady(args, FindShooterOfUser(ResolveUser(self, args.state())),
                      1);
}

LONEMS_SCRIPT_METHOD(User, shooterClear, "(self) -> boolean") {
  return ShooterClear(args,
                      FindShooterOfUser(ResolveUser(self, args.state())));
}

LONEMS_SCRIPT_METHOD(User, shooterFail, "(self) -> boolean") {
  return ShooterFail(args, FindShooterOfUser(ResolveUser(self, args.state())));
}

LONEMS_SCRIPT_METHOD(User, shooterAddBattery,
                     "(self, kind: number, charges: number?) -> boolean") {
  return ShooterAddBattery(
      args, FindShooterOfUser(ResolveUser(self, args.state())), 1);
}

LONEMS_SCRIPT_METHOD(User, shooterLevelUp, "(self) -> boolean") {
  return ShooterLevelUp(args,
                        FindShooterOfUser(ResolveUser(self, args.state())));
}

LONEMS_SCRIPT_METHOD(User, shooterAddHeart, "(self) -> boolean") {
  return ShooterAddHeart(args,
                         FindShooterOfUser(ResolveUser(self, args.state())));
}

LONEMS_SCRIPT_METHOD(
    User, shooterState,
    "(self) -> { hearts: number, level: number, stage: number }?") {
  return ShooterState(args,
                      FindShooterOfUser(ResolveUser(self, args.state())));
}

LONEMS_SCRIPT_METHOD(User, shooterEnd, "(self) -> ()") {
  return ShooterEnd(FindShooterOfUser(ResolveUser(self, args.state())));
}

LONEMS_SCRIPT_METHOD(
    Instance, shooterReady,
    "(self, characterId: number, stage: number, boss: boolean) -> boolean") {
  return ShooterReady(args, FindShooterOfMember(self, args), 2);
}

LONEMS_SCRIPT_METHOD(Instance, shooterClear,
                     "(self, characterId: number) -> boolean") {
  return ShooterClear(args, FindShooterOfMember(self, args));
}

LONEMS_SCRIPT_METHOD(Instance, shooterFail,
                     "(self, characterId: number) -> boolean") {
  return ShooterFail(args, FindShooterOfMember(self, args));
}

LONEMS_SCRIPT_METHOD(
    Instance, shooterAddBattery,
    "(self, characterId: number, kind: number, charges: number?) -> boolean") {
  return ShooterAddBattery(args, FindShooterOfMember(self, args), 2);
}

LONEMS_SCRIPT_METHOD(Instance, shooterLevelUp,
                     "(self, characterId: number) -> boolean") {
  return ShooterLevelUp(args, FindShooterOfMember(self, args));
}

LONEMS_SCRIPT_METHOD(Instance, shooterAddHeart,
                     "(self, characterId: number) -> boolean") {
  return ShooterAddHeart(args, FindShooterOfMember(self, args));
}

LONEMS_SCRIPT_METHOD(Instance, shooterState,
                     "(self, characterId: number) -> { hearts: number, "
                     "level: number, stage: number }?") {
  return ShooterState(args, FindShooterOfMember(self, args));
}

LONEMS_SCRIPT_METHOD(Instance, shooterEnd,
                     "(self, characterId: number) -> ()") {
  return ShooterEnd(FindShooterOfMember(self, args));
}

}
