#include <lua.h>
#include <lualib.h>

#include <cstdint>
#include <expected>
#include <optional>
#include <utility>

#include "game/constants/star_planet/star_planet_constants.h"
#include "game/star_planet/star_planet_rewards.h"
#include "script/binding/binding.h"
#include "script/binding/user.h"
#include "server/channel/star_planet_world_events.h"
#include "user/user.h"
#include "user/world_notifier.h"

namespace lonems::script {

namespace {

using game::constants::StarPlanetWorldEventKind;
using game::star_planet::StarPlanetClaimResult;

[[nodiscard]] int32_t WorldEventClaimCode(const StarPlanetClaimResult result) {
  return static_cast<int32_t>(std::to_underlying(result));
}

[[nodiscard]] server::StarPlanetWorldEvents* WorldEventsOf(
    const user::User& user) {
  user::WorldNotifier* notifier = user.world_notifier();
  return notifier != nullptr ? notifier->FindStarPlanetWorldEvents() : nullptr;
}

[[nodiscard]] std::optional<StarPlanetWorldEventKind> PrizeKindOf(
    const int32_t kind) {
  switch (kind) {
    case std::to_underlying(StarPlanetWorldEventKind::kLuckyTicket):
    case std::to_underlying(StarPlanetWorldEventKind::kHundredBingo):
    case std::to_underlying(StarPlanetWorldEventKind::kHundredRps):
      return static_cast<StarPlanetWorldEventKind>(kind);
    default:
      return std::nullopt;
  }
}

int PushCodeAndNumber(lua_State* state, const StarPlanetClaimResult result,
                      const int32_t number) {
  lua_pushinteger(state, WorldEventClaimCode(result));
  lua_pushinteger(state, number);
  return 2;
}

}  // namespace

// Frilly. The ticket is spent here, so a closed talk loses it
LONEMS_SCRIPT_METHOD(User, drawStarPlanetLuckyTicket,
                     "(self) -> (number, number, boolean)") {
  user::User& user = ResolveUser(self, args.state());
  server::StarPlanetWorldEvents* events = WorldEventsOf(user);
  const server::StarPlanetLuckyTicketResult draw =
      events != nullptr ? events->DrawLuckyTicket(user)
                        : server::StarPlanetLuckyTicketResult{
                              .result = StarPlanetClaimResult::kClosed};
  lua_State* state = args.state();
  lua_pushinteger(state, WorldEventClaimCode(draw.result));
  lua_pushinteger(state, draw.marks);
  lua_pushboolean(state, draw.can_redraw ? 1 : 0);
  return 3;
}

// Trial and Error: the one second draw
LONEMS_SCRIPT_METHOD(User, redrawStarPlanetLuckyTicket,
                     "(self) -> (number, number)") {
  user::User& user = ResolveUser(self, args.state());
  server::StarPlanetWorldEvents* events = WorldEventsOf(user);
  if (events == nullptr) {
    return PushCodeAndNumber(args.state(), StarPlanetClaimResult::kClosed, 0);
  }
  const server::StarPlanetLuckyTicketResult draw =
      events->RedrawLuckyTicket(user);
  return PushCodeAndNumber(args.state(), draw.result, draw.marks);
}

// The Star Points of the drawn marks
LONEMS_SCRIPT_METHOD(User, claimStarPlanetLuckyTicket,
                     "(self) -> (number, number)") {
  user::User& user = ResolveUser(self, args.state());
  server::StarPlanetWorldEvents* events = WorldEventsOf(user);
  if (events == nullptr) {
    return PushCodeAndNumber(args.state(), StarPlanetClaimResult::kClosed, 0);
  }
  const std::expected<int32_t, StarPlanetClaimResult> points =
      events->ClaimLuckyTicket(user);
  return PushCodeAndNumber(
      args.state(), points ? StarPlanetClaimResult::kDone : points.error(),
      points.value_or(0));
}

// A photo op celebrity: the Star Points of the pose at the click
LONEMS_SCRIPT_METHOD(User, takeStarPlanetPhoto,
                     "(self, npcId: number) -> (number, number)") {
  user::User& user = ResolveUser(self, args.state());
  const int32_t npc_id = args.CheckInt(1);
  server::StarPlanetWorldEvents* events = WorldEventsOf(user);
  if (events == nullptr) {
    return PushCodeAndNumber(args.state(), StarPlanetClaimResult::kClosed, 0);
  }
  const std::expected<int32_t, StarPlanetClaimResult> points =
      events->TakePhoto(user, npc_id);
  return PushCodeAndNumber(
      args.state(), points ? StarPlanetClaimResult::kDone : points.error(),
      points.value_or(0));
}

// kind 0 Lucky Ticket, 1 Star Bingo, 2 1 vs 100 RPS
LONEMS_SCRIPT_METHOD(User, hasStarPlanetEventPrize,
                     "(self, kind: number) -> boolean") {
  const user::User& user = ResolveUser(self, args.state());
  const std::optional<StarPlanetWorldEventKind> kind =
      PrizeKindOf(args.CheckInt(1));
  const server::StarPlanetWorldEvents* events = WorldEventsOf(user);
  return args.Return(kind && events != nullptr &&
                     server::StarPlanetWorldEvents::HasPrize(user, *kind));
}

LONEMS_SCRIPT_METHOD(User, claimStarPlanetEventPrize,
                     "(self, kind: number) -> number") {
  user::User& user = ResolveUser(self, args.state());
  const std::optional<StarPlanetWorldEventKind> kind =
      PrizeKindOf(args.CheckInt(1));
  server::StarPlanetWorldEvents* events = WorldEventsOf(user);
  if (!kind) {
    return args.Return(WorldEventClaimCode(StarPlanetClaimResult::kInvalid));
  }
  if (events == nullptr) {
    return args.Return(WorldEventClaimCode(StarPlanetClaimResult::kClosed));
  }
  return args.Return(WorldEventClaimCode(events->ClaimPrize(user, *kind)));
}

}  // namespace lonems::script
