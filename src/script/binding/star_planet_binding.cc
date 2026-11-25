#include <lua.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>
#include <utility>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field_state.h"
#include "game/field/star_planet/star_planet_run.h"
#include "game/star_planet/star_planet.h"
#include "game/star_planet/star_planet_data.h"
#include "script/binding/binding.h"
#include "script/binding/user.h"
#include "script/conversation.h"
#include "script/script_engine.h"
#include "user/star_planet/user_star_planet.h"
#include "user/user.h"
#include "user/world_notifier.h"
#include "util/time.h"

namespace lonems::script {
namespace {

namespace sp = game::star_planet;

[[nodiscard]] int32_t StarPlanetExpGaugePercent(
    const user::UserStarPlanet& star_planet, const int64_t now) {
  constexpr int32_t kPercentPerStep = 25;
  constexpr int32_t kMaxSteps = 4;
  const game::character::StarPlanetRecord& record = star_planet.record();
  const int32_t today = sp::StarPlanetDay(now);
  if (star_planet.data() == nullptr ||
      star_planet.data()->exp_gauge_star_points_per_step <= 0 ||
      record.daily_day != today || record.exp_gauge_redeemed_day == today) {
    return 0;
  }
  return std::min(record.daily_star_point /
                      star_planet.data()->exp_gauge_star_points_per_step,
                  kMaxSteps) *
         kPercentPerStep;
}

void SetStarPlanetInteger(lua_State* state, const char* key,
                          const int32_t value) {
  lua_pushinteger(state, value);
  lua_setfield(state, -2, key);
}

void PushStarPlanetGames(lua_State* state,
                         const game::character::CharacterRecords& records) {
  lua_createtable(
      state, static_cast<int>(game::constants::kStarPlanetMiniGames.size()), 0);
  int index = 0;
  for (const sp::StarPlanetMiniGame game :
       game::constants::kStarPlanetMiniGames) {
    const game::character::StarPlanetGameRecord* played =
        sp::FindStarPlanetGame(records, game);
    lua_createtable(state, 0, 4);
    SetStarPlanetInteger(state, "gameId", std::to_underlying(game));
    SetStarPlanetInteger(state, "point",
                         played != nullptr ? played->rank_score : 0);
    SetStarPlanetInteger(state, "playCount",
                         played != nullptr ? played->play_count : 0);
    SetStarPlanetInteger(state, "winCount",
                         played != nullptr ? played->win_count : 0);
    lua_rawseti(state, -2, ++index);
  }
}

}  // namespace

// Ends the talk with the warp. A refusal returns the chat notice instead
LONEMS_SCRIPT_METHOD(User, enterStarPlanet, "(self) -> string") {
  user::User& user = ResolveUser(self, args.state());
  const std::expected<game::field::TransferTarget, std::string_view> target =
      user.star_planet().EnterStarPlanet(true);
  if (!target) {
    return args.Return(target.error());
  }
  return ScriptEngine::From(args.state())
      .End(args.state(),
           WarpAction{.field_id = target->field_id, .portal = {}});
}

LONEMS_SCRIPT_METHOD(User, leaveStarPlanet, "(self) -> never") {
  const game::field::TransferTarget target =
      ResolveUser(self, args.state()).star_planet().LeaveStarPlanet();
  return ScriptEngine::From(args.state())
      .End(args.state(),
           WarpAction{.field_id = target.field_id,
                      .portal = static_cast<int32_t>(target.portal)});
}

LONEMS_SCRIPT_METHOD(
    User, starPlanet,
    "(self) -> {starPoint: number, grade: number, isShiningStar: boolean, "
    "roundStarPoint: number, retentionRemaining: number, dailyStarPoint: "
    "number, expGauge: number, games: {{gameId: number, point: number, "
    "playCount: number, winCount: number}}}") {
  lua_State* state = args.state();
  const user::User& user = ResolveUser(self, state);
  const game::character::StarPlanetRecord& record = user.star_planet().record();
  const int64_t now = util::NowUnixMillis();
  const int32_t today = sp::StarPlanetDay(now);
  lua_createtable(state, 0, 8);
  SetStarPlanetInteger(state, "starPoint", record.star_point);
  SetStarPlanetInteger(state, "grade", user.star_planet().grade(now));
  lua_pushboolean(state, sp::IsShiningStar(record, now) ? 1 : 0);
  lua_setfield(state, -2, "isShiningStar");
  SetStarPlanetInteger(state, "roundStarPoint", record.round_star_point);
  SetStarPlanetInteger(state, "retentionRemaining",
                       sp::RetentionRemaining(record));
  SetStarPlanetInteger(state, "dailyStarPoint",
                       record.daily_day == today ? record.daily_star_point : 0);
  SetStarPlanetInteger(state, "expGauge",
                       StarPlanetExpGaugePercent(user.star_planet(), now));
  PushStarPlanetGames(state, user.character_data().records());
  lua_setfield(state, -2, "games");
  return 1;
}

// LP 1164 for the game. False when the game has no run or the user is busy
LONEMS_SCRIPT_METHOD(User, openStarPlanetMatching,
                     "(self, gameId: number) -> boolean") {
  user::User& user = ResolveUser(self, args.state());
  const int32_t game_id = args.CheckInt(1);
  user::WorldNotifier* notifier = user.world_notifier();
  return args.Return(notifier != nullptr &&
                     notifier->OnStarPlanetMatchingRequested(user, game_id));
}

// LP 339 of the last game, once. False when none is pending
LONEMS_SCRIPT_METHOD(User, sendStarPlanetResult, "(self) -> boolean") {
  return args.Return(game::field::star_planet::SendStarPlanetResult(
      ResolveUser(self, args.state())));
}

// Ends the talk with a warp to the floor the last game was matched from
LONEMS_SCRIPT_METHOD(User, returnToStarArena, "(self) -> never") {
  const user::User& user = ResolveUser(self, args.state());
  const std::optional<user::StarArenaReturn>& back =
      user.star_planet().arena_return();
  return ScriptEngine::From(args.state())
      .End(args.state(),
           WarpAction{.field_id = back ? back->field_id
                                       : game::constants::kStarPlanetGateway,
                      .portal = {}});
}

}  // namespace lonems::script
