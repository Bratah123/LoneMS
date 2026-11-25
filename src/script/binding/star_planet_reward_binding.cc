#include <lua.h>
#include <lualib.h>

#include <cstdint>
#include <expected>
#include <limits>
#include <string_view>
#include <utility>

#include "game/star_planet/star_planet.h"
#include "game/star_planet/star_planet_rewards.h"
#include "script/binding/binding.h"
#include "script/binding/user.h"
#include "user/star_planet/user_star_planet.h"
#include "user/user.h"
#include "util/time.h"

namespace lonems::script {

namespace {

using game::star_planet::StarPlanetClaimResult;

[[nodiscard]] int32_t ClaimCode(const StarPlanetClaimResult result) {
  return static_cast<int32_t>(std::to_underlying(result));
}

}  // namespace

LONEMS_SCRIPT_METHOD(User, isStarPlanetShiningStar, "(self) -> boolean") {
  const user::User& user = ResolveUser(self, args.state());
  return args.Return(game::star_planet::IsShiningStar(
      user.star_planet().record(), util::NowUnixMillis()));
}

LONEMS_SCRIPT_METHOD(User, claimStarPlanetGradeReward, "(self) -> number") {
  return args.Return(ClaimCode(
      ResolveUser(self, args.state()).star_planet().ClaimGradeReward()));
}

LONEMS_SCRIPT_METHOD(User, claimShiningStarReward,
                     "(self, petItemId: number) -> number") {
  user::User& user = ResolveUser(self, args.state());
  return args.Return(
      ClaimCode(user.star_planet().ClaimShiningStarReward(args.CheckInt(1))));
}

LONEMS_SCRIPT_METHOD(User, claimUnpaidStarPoint, "(self) -> number") {
  return args.Return(
      ResolveUser(self, args.state()).star_planet().ClaimUnpaidStarPoint());
}

LONEMS_SCRIPT_METHOD(User, completeStarPlanetDailyGoal,
                     "(self, questId: number) -> number") {
  user::User& user = ResolveUser(self, args.state());
  const int32_t quest_id = args.CheckInt(1);
  if (quest_id <= 0 ||
      std::cmp_greater(quest_id, std::numeric_limits<uint16_t>::max())) {
    return args.Return(ClaimCode(StarPlanetClaimResult::kNotFound));
  }
  return args.Return(ClaimCode(
      user.star_planet().CompleteDailyGoal(static_cast<uint16_t>(quest_id))));
}

LONEMS_SCRIPT_METHOD(User, starPlanetExpGauge, "(self) -> number") {
  return args.Return(
      ResolveUser(self, args.state()).star_planet().ExpGaugePercent());
}

LONEMS_SCRIPT_METHOD(User, redeemStarPlanetExpGauge,
                     "(self) -> (number, number)") {
  user::User& user = ResolveUser(self, args.state());
  const std::expected<int32_t, StarPlanetClaimResult> coupon =
      user.star_planet().RedeemExpGauge();
  lua_State* state = args.state();
  lua_pushinteger(
      state, ClaimCode(coupon ? StarPlanetClaimResult::kDone : coupon.error()));
  lua_pushinteger(state, coupon.value_or(0));
  return 2;
}

LONEMS_SCRIPT_METHOD(User, tellStarPlanetFortune,
                     "(self) -> (number, number, boolean)") {
  user::User& user = ResolveUser(self, args.state());
  const auto fortune = user.star_planet().TellFortune();
  lua_State* state = args.state();
  lua_pushinteger(state, ClaimCode(fortune ? StarPlanetClaimResult::kDone
                                           : fortune.error()));
  lua_pushinteger(state, fortune ? fortune->item_id : 0);
  lua_pushboolean(state, fortune && fortune->autograph ? 1 : 0);
  return 3;
}

LONEMS_SCRIPT_METHOD(User, starPlanetCafeMenu,
                     "(self) -> { { itemId: number, price: number } }") {
  user::User& user = ResolveUser(self, args.state());
  const game::star_planet::StarPlanetData& data =
      user.star_planet().data() != nullptr
          ? *user.star_planet().data()
          : game::star_planet::StarPlanetRules();
  lua_State* state = args.state();
  lua_createtable(state, static_cast<int>(data.cafe_menu.size()), 0);
  int index = 0;
  for (const game::star_planet::StarPlanetCafeItem& drink : data.cafe_menu) {
    lua_createtable(state, 0, 2);
    lua_pushinteger(state, drink.item_id);
    lua_setfield(state, -2, "itemId");
    lua_pushinteger(state, drink.price);
    lua_setfield(state, -2, "price");
    lua_rawseti(state, -2, ++index);
  }
  return 1;
}

LONEMS_SCRIPT_METHOD(User, buyStarPlanetCafeDrink,
                     "(self, itemId: number) -> number") {
  user::User& user = ResolveUser(self, args.state());
  return args.Return(
      ClaimCode(user.star_planet().BuyCafeDrink(args.CheckInt(1))));
}

LONEMS_SCRIPT_METHOD(User, useStarPlanetMountCoupon,
                     "(self, itemId: number) -> number") {
  user::User& user = ResolveUser(self, args.state());
  return args.Return(
      ClaimCode(user.star_planet().UseMountCoupon(args.CheckInt(1))));
}

LONEMS_SCRIPT_METHOD(User, openTrendShop, "(self) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state()).star_planet().OpenTrendShop());
}

LONEMS_SCRIPT_METHOD(User, canPostScreenMessage, "(self) -> number") {
  return args.Return(
      ClaimCode(ResolveUser(self, args.state())
                    .star_planet()
                    .CanPostScreenMessage(util::NowUnixMillis())));
}

LONEMS_SCRIPT_METHOD(User, postScreenMessage,
                     "(self, text: string) -> number") {
  user::User& user = ResolveUser(self, args.state());
  return args.Return(
      ClaimCode(user.star_planet().PostScreenMessage(args.CheckString(1))));
}

}  // namespace lonems::script
