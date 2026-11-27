#include <lua.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/inventory/inventory.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/item/potential.h"
#include "script/binding/user.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/item_info.h"

namespace lonems::script {
namespace {

using game::inventory::InventoryItem;
using game::inventory::InventoryType;

std::optional<int64_t> ParseEquipSn(const std::string_view text) {
  if (text.size() > std::numeric_limits<int64_t>::digits10 + 1U) {
    return std::nullopt;
  }
  return util::ParseInt64(text);
}

// The equip at the position when it is still the one the script listed
std::optional<game::item::UpgradeTarget> ThemeParkTarget(const user::User& user,
                                                         const ScriptArgs& args,
                                                         const int index) {
  const auto sn = ParseEquipSn(args.CheckString(index + 1));
  auto target = user.item_upgrade().FindUpgradeTarget(args.CheckInt(index));
  if (!sn || !target || target->equip.sn != *sn) {
    return std::nullopt;
  }
  return *std::move(target);
}

void PushThemeParkLines(
    lua_State* state, const std::span<const game::item::PotentialLine> lines) {
  lua_createtable(state, static_cast<int>(lines.size()), 0);
  int index = 0;
  for (const game::item::PotentialLine& line : lines) {
    lua_createtable(state, 0, 4);
    lua_pushlstring(state, line.text.data(), line.text.size());
    lua_setfield(state, -2, "text");
    lua_pushlstring(state, line.stat.data(), line.stat.size());
    lua_setfield(state, -2, "stat");
    lua_pushinteger(state, line.value);
    lua_setfield(state, -2, "value");
    lua_pushinteger(state, line.grade);
    lua_setfield(state, -2, "grade");
    lua_rawseti(state, -2, ++index);
  }
}

bool IsAdditionalCube(const int32_t cube_id) {
  return game::item::GetCubeCashSlotItemType(cube_id) ==
         game::item::CubeCashSlotItemType::kAdditionalUnrelease;
}

}  // namespace

LONEMS_SCRIPT_METHOD(User, themeParkEquips,
                     "(self) -> {{position: number, itemId: number, sn: "
                     "string, bonus: boolean}}") {
  auto* state = args.state();
  const auto& user = ResolveUser(self, state);
  const auto& bag = user.character_data().inventory(InventoryType::kEquip);
  const int64_t now = util::NowUnixMillis();
  lua_createtable(state, 0, 0);
  int index = 0;
  bag.ForEachItem([&](const InventoryItem& slot) {
    const auto* equip = std::get_if<game::item::ItemSlotEquip>(&slot.item);
    if (equip == nullptr || bag.held(slot.position) != 0 ||
        equip->base.IsExpired(now)) {
      return;
    }
    const bool main = equip->IsReleased() && equip->GetGrade() != 0;
    const bool bonus = game::item::GetAdditionalOptionCount(*equip) != 0;
    if (!main && !bonus) {
      return;
    }
    lua_createtable(state, 0, 4);
    lua_pushinteger(state, slot.position);
    lua_setfield(state, -2, "position");
    lua_pushinteger(state, equip->base.item_id);
    lua_setfield(state, -2, "itemId");
    const std::string sn = std::to_string(slot.sn);
    lua_pushlstring(state, sn.data(), sn.size());
    lua_setfield(state, -2, "sn");
    lua_pushboolean(state, static_cast<int>(bonus));
    lua_setfield(state, -2, "bonus");
    lua_rawseti(state, -2, ++index);
  });
  return 1;
}

LONEMS_SCRIPT_METHOD(
    User, themeParkCubeFee,
    "(self, position: number, sn: string, cubeId: number) -> number?") {
  const auto& user = ResolveUser(self, args.state());
  const auto sn = ParseEquipSn(args.CheckString(2));
  const auto fee = user.item_upgrade().QuoteNpcCube(
      args.CheckInt(3), args.CheckInt(1), sn.value_or(0));
  if (!sn || !fee) {
    lua_pushnil(args.state());
    return 1;
  }
  return args.Return(*fee);
}

LONEMS_SCRIPT_METHOD(User, themeParkCarried,
                     "(self, cubeId: number) -> number") {
  return args.Return(ResolveUser(self, args.state())
                         .item_upgrade()
                         .CountCarriedCubes(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, themeParkLines,
                     "(self, position: number, sn: string, bonus: boolean?) -> "
                     "{{text: string, stat: string, value: number, grade: "
                     "number}}") {
  const auto target = ThemeParkTarget(ResolveUser(self, args.state()), args, 1);
  PushThemeParkLines(
      args.state(),
      target ? game::item::DescribePotentialLines(
                   target->equip, target->equip_item, args.OptBool(3, false))
             : std::vector<game::item::PotentialLine>{});
  return 1;
}

LONEMS_SCRIPT_METHOD(
    User, themeParkStats,
    "(self, position: number, sn: string, cubeId: number) -> {string}") {
  auto* state = args.state();
  const auto target = ThemeParkTarget(ResolveUser(self, state), args, 1);
  std::vector<std::string> stats;
  if (target) {
    const int32_t cube_id = args.CheckInt(3);
    const game::item::PotentialOptionLevels levels =
        game::item::GetItemPotentialOptionLevel(target->equip,
                                                &target->equip_item);
    const int32_t level =
        levels[IsAdditionalCube(cube_id) ? game::item::kMainPotentialOptionCount
                                         : 0];
    for (const int32_t option :
         game::item::GetCubeOptionCandidates(cube_id, *target)) {
      game::item::PotentialLine line =
          game::item::DescribePotentialOption(option, level);
      if (!line.stat.empty() && !std::ranges::contains(stats, line.stat)) {
        stats.push_back(std::move(line.stat));
      }
    }
  }
  lua_createtable(state, static_cast<int>(stats.size()), 0);
  int index = 0;
  for (const std::string& stat : stats) {
    lua_pushlstring(state, stat.data(), stat.size());
    lua_rawseti(state, -2, ++index);
  }
  return 1;
}

LONEMS_SCRIPT_METHOD(
    User, themeParkCube,
    "(self, position: number, sn: string, cubeId: number, carried: boolean, "
    "maplePoints: number) -> ({grade: number, lines: {{text: string, stat: "
    "string, value: number, grade: number}}}?, string)") {
  auto& user = ResolveUser(self, args.state());
  const auto refuse = [&](const std::string_view reason) {
    lua_pushnil(args.state());
    lua_pushlstring(args.state(), reason.data(), reason.size());
    return 2;
  };
  const auto sn = ParseEquipSn(args.CheckString(2));
  if (!sn) {
    return refuse("equip moved");
  }
  const int32_t cube_id = args.CheckInt(3);
  const auto rolled =
      user.item_upgrade().UseNpcCube({.cube_id = cube_id,
                                      .equip_position = args.CheckInt(1),
                                      .equip_sn = *sn,
                                      .carried = args.OptBool(4, false),
                                      .maple_points = args.CheckInt(5)});
  if (!rolled) {
    return refuse(rolled.error());
  }
  const bool bonus = IsAdditionalCube(cube_id);
  const wz::ItemTemplate* item =
      wz::ItemInfo::Get().GetItem(rolled->base.item_id);
  auto* state = args.state();
  lua_createtable(state, 0, 2);
  lua_pushinteger(state, bonus ? rolled->GetAdditionalGrade()
                               : int32_t{rolled->GetGrade()});
  lua_setfield(state, -2, "grade");
  PushThemeParkLines(
      state, item != nullptr
                 ? game::item::DescribePotentialLines(*rolled, *item, bonus)
                 : std::vector<game::item::PotentialLine>{});
  lua_setfield(state, -2, "lines");
  lua_pushliteral(state, "");
  return 2;
}

}  // namespace lonems::script
