#include <lua.h>
#include <lualib.h>

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "game/constants/instance/monster_park_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/monster_park/monster_park.h"
#include "script/binding/binding.h"
#include "script/binding/user.h"
#include "user/user.h"

namespace lonems::script {

namespace {

using game::constants::MonsterParkTierInfo;

int32_t MonsterParkLevel(const user::User& user) {
  return user.character_data().character_stat().level;
}

void SetMonsterParkNumber(lua_State* state, const char* key,
                          const int64_t value) {
  lua_pushnumber(state, static_cast<double>(value));
  lua_setfield(state, -2, key);
}

void SetMonsterParkString(lua_State* state, const char* key,
                          const std::string_view value) {
  lua_pushlstring(state, value.data(), value.size());
  lua_setfield(state, -2, key);
}

void PushMonsterParkTier(lua_State* state, const std::string_view name,
                         const int32_t level_min, const int32_t level_max,
                         const int32_t ticket, const int32_t piece,
                         const int32_t price) {
  lua_createtable(state, 0, 6);
  SetMonsterParkString(state, "name", name);
  SetMonsterParkNumber(state, "levelMin", level_min);
  SetMonsterParkNumber(state, "levelMax", level_max);
  SetMonsterParkNumber(state, "ticket", ticket);
  SetMonsterParkNumber(state, "piece", piece);
  SetMonsterParkNumber(state, "price", price);
}

// The named tier, else the tier of the user's level
const MonsterParkTierInfo* ResolveMonsterParkTier(const user::User& user,
                                                  const ScriptArgs& args,
                                                  const int index) {
  const std::optional<std::string_view> name = args.OptString(index);
  return name ? game::field::FindMonsterParkTier(*name)
              : game::field::MonsterParkTierOf(MonsterParkLevel(user));
}

}  // namespace

LONEMS_SCRIPT_FUNCTION(monsterParkCourse,
                       "(slug: string) -> { field: number, name: string, "
                       "tier: string, levelMin: number, levelMax: number }?") {
  lua_State* state = args.state();
  const game::constants::MonsterParkCourseInfo* course =
      game::field::FindMonsterParkCourse(args.CheckString(1));
  if (course == nullptr) {
    lua_pushnil(state);
    return 1;
  }
  const MonsterParkTierInfo& tier =
      game::field::GetMonsterParkTier(course->tier);
  lua_createtable(state, 0, 5);
  SetMonsterParkNumber(state, "field", course->base_field);
  SetMonsterParkString(state, "name", course->name);
  SetMonsterParkString(state, "tier", tier.name);
  SetMonsterParkNumber(state, "levelMin", tier.level_min);
  SetMonsterParkNumber(state, "levelMax", tier.level_max);
  return 1;
}

LONEMS_SCRIPT_FUNCTION(monsterParkExtreme,
                       "(slug: string) -> { field: number, name: string, "
                       "bossLastForm: number }?") {
  lua_State* state = args.state();
  const game::constants::MonsterParkExtremeInfo* extreme =
      game::field::FindMonsterParkExtreme(args.CheckString(1));
  if (extreme == nullptr) {
    lua_pushnil(state);
    return 1;
  }
  lua_createtable(state, 0, 3);
  SetMonsterParkNumber(state, "field", extreme->field);
  SetMonsterParkString(state, "name", extreme->name);
  SetMonsterParkNumber(state, "bossLastForm", extreme->boss_last_form);
  return 1;
}

LONEMS_SCRIPT_METHOD(User, monsterParkTier,
                     "(self, name: string?) -> { name: string, levelMin: "
                     "number, levelMax: number, ticket: number, piece: "
                     "number, price: number }?") {
  const user::User& user = ResolveUser(self, args.state());
  lua_State* state = args.state();
  if (args.OptString(1) == game::constants::kMonsterParkExtremeName) {
    PushMonsterParkTier(state, game::constants::kMonsterParkExtremeName,
                        game::constants::kMonsterParkExtremeLevelMin,
                        game::constants::kMonsterParkExtremeLevelMax,
                        game::constants::kMonsterParkExtremeTicket,
                        game::field::GetMonsterParkTier(
                            game::constants::MonsterParkTier::kBeginner)
                            .piece,
                        0);
    return 1;
  }
  const MonsterParkTierInfo* tier = ResolveMonsterParkTier(user, args, 1);
  if (tier == nullptr) {
    lua_pushnil(state);
    return 1;
  }
  PushMonsterParkTier(state, tier->name, tier->level_min, tier->level_max,
                      tier->ticket, tier->piece, tier->ticket_price);
  return 1;
}

LONEMS_SCRIPT_METHOD(User, monsterParkCourses,
                     "(self, tier: string?) -> { { event: string, name: "
                     "string, levelMin: number, levelMax: number } }") {
  const user::User& user = ResolveUser(self, args.state());
  lua_State* state = args.state();
  const MonsterParkTierInfo* tier = ResolveMonsterParkTier(user, args, 1);
  lua_createtable(state, 0, 0);
  if (tier == nullptr) {
    return 1;
  }
  int index = 0;
  for (const game::constants::MonsterParkCourseInfo& course :
       game::constants::kMonsterParkCourses) {
    if (course.tier != tier->tier) {
      continue;
    }
    lua_createtable(state, 0, 4);
    SetMonsterParkString(state, "event",
                         game::field::MonsterParkEventName(course));
    SetMonsterParkString(state, "name", course.name);
    SetMonsterParkNumber(state, "levelMin", course.level_min);
    SetMonsterParkNumber(state, "levelMax", course.level_max);
    lua_rawseti(state, -2, ++index);
  }
  return 1;
}

LONEMS_SCRIPT_METHOD(User, monsterParkExtremes,
                     "(self) -> { { event: string, name: string } }") {
  static_cast<void>(ResolveUser(self, args.state()));
  lua_State* state = args.state();
  lua_createtable(state, 0, 0);
  int index = 0;
  for (const game::constants::MonsterParkExtremeInfo& extreme :
       game::constants::kMonsterParkExtremes) {
    lua_createtable(state, 0, 2);
    SetMonsterParkString(state, "event",
                         game::field::MonsterParkEventName(extreme));
    SetMonsterParkString(state, "name", extreme.name);
    lua_rawseti(state, -2, ++index);
  }
  return 1;
}

LONEMS_SCRIPT_METHOD(User, monsterParkEntries, "(self) -> (number, number)") {
  const user::User& user = ResolveUser(self, args.state());
  static_cast<void>(args.Return(game::field::MonsterParkEntriesToday(
      user.character_data(), std::chrono::system_clock::now())));
  return 1 + args.Return(game::constants::kMonsterParkDailyEntries);
}

LONEMS_SCRIPT_METHOD(User, monsterParkTicketBuysLeft, "(self) -> number") {
  const user::User& user = ResolveUser(self, args.state());
  return args.Return(game::field::MonsterParkTicketBuysLeft(
      user.character_data(), std::chrono::system_clock::now()));
}

// "ok" or the MonsterParkTicketResult name, "unknown" for a bad tier
LONEMS_SCRIPT_METHOD(User, monsterParkBuyTicket,
                     "(self, tier: string) -> string") {
  user::User& user = ResolveUser(self, args.state());
  const MonsterParkTierInfo* tier =
      game::field::FindMonsterParkTier(args.CheckString(1));
  if (tier == nullptr) {
    return args.Return(std::string_view("unknown"));
  }
  return args.Return(game::field::MonsterParkTicketResultName(
      game::field::BuyMonsterParkTicket(user, *tier,
                                        std::chrono::system_clock::now())));
}

LONEMS_SCRIPT_METHOD(User, monsterParkExchangeTicket,
                     "(self, tier: string) -> string") {
  user::User& user = ResolveUser(self, args.state());
  const MonsterParkTierInfo* tier =
      game::field::FindMonsterParkTier(args.CheckString(1));
  if (tier == nullptr) {
    return args.Return(std::string_view("unknown"));
  }
  return args.Return(game::field::MonsterParkTicketResultName(
      game::field::ExchangeMonsterParkTicket(user, *tier)));
}

LONEMS_SCRIPT_METHOD(User, monsterParkExchangeExtreme, "(self) -> string") {
  user::User& user = ResolveUser(self, args.state());
  return args.Return(game::field::MonsterParkTicketResultName(
      game::field::ExchangeMonsterParkExtremeTicket(
          user, std::chrono::system_clock::now())));
}

LONEMS_SCRIPT_METHOD(User, monsterParkExtremeProgress,
                     "(self) -> { kills: number, goal: number, summoned: "
                     "boolean }?") {
  const user::User& user = ResolveUser(self, args.state());
  lua_State* state = args.state();
  const game::field::MonsterParkRules* rules =
      game::field::FindMonsterParkRules(user);
  if (rules == nullptr || rules->extreme() == nullptr) {
    lua_pushnil(state);
    return 1;
  }
  const game::field::MonsterParkExtremeProgress progress =
      rules->extreme_progress();
  lua_createtable(state, 0, 3);
  SetMonsterParkNumber(state, "kills", progress.kills);
  SetMonsterParkNumber(state, "goal", progress.goal);
  lua_pushboolean(state, progress.summoned ? 1 : 0);
  lua_setfield(state, -2, "summoned");
  return 1;
}

LONEMS_SCRIPT_METHOD(User, monsterParkSummonBoss, "(self) -> string") {
  const user::User& user = ResolveUser(self, args.state());
  game::field::MonsterParkRules* rules =
      game::field::FindMonsterParkRules(user);
  game::field::FieldInstance* instance =
      user.field() != nullptr ? user.field()->instance() : nullptr;
  if (rules == nullptr || instance == nullptr) {
    return args.Return(game::field::MonsterParkSummonResultName(
        game::field::MonsterParkSummonResult::kNotHere));
  }
  return args.Return(game::field::MonsterParkSummonResultName(
      rules->SummonBoss(*instance, user)));
}

}  // namespace lonems::script
