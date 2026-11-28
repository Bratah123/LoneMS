#include <lua.h>

#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/item/item_slot.h"
#include "game/item/potential.h"
#include "script/binding/user.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/user.h"
#include "util/numeric.h"
#include "wz/item_info.h"

namespace lonems::script {
namespace {

std::optional<int64_t> ParseSecondaryTransferSn(const std::string_view text) {
  if (text.size() > std::numeric_limits<int64_t>::digits10 + 1U) {
    return std::nullopt;
  }
  return util::ParseInt64(text);
}

std::expected<std::optional<user::TargetStoneShield>, std::string_view>
ParseOptionalTargetShield(const ScriptArgs& args, const int position_index) {
  const bool has_position = !args.IsNone(position_index);
  const bool has_sn = !args.IsNone(position_index + 1);
  if (!has_position && !has_sn) {
    return std::optional<user::TargetStoneShield>{std::nullopt};
  }
  if (!has_position || !has_sn) {
    return std::unexpected("Stone Shield changed");
  }
  const int32_t raw_position = args.CheckInt(position_index);
  const auto sn =
      ParseSecondaryTransferSn(args.CheckString(position_index + 1));
  if (!std::in_range<int16_t>(raw_position) || !sn) {
    return std::unexpected("Stone Shield changed");
  }
  return std::optional<user::TargetStoneShield>{user::TargetStoneShield{
      .position = static_cast<int16_t>(raw_position), .sn = *sn}};
}

void PushSecondaryTransferLines(
    lua_State* state, const std::span<const game::item::PotentialLine> lines) {
  lua_createtable(state, static_cast<int>(lines.size()), 0);
  int index = 0;
  for (const game::item::PotentialLine& line : lines) {
    lua_createtable(state, 0, 2);
    lua_pushlstring(state, line.text.data(), line.text.size());
    lua_setfield(state, -2, "text");
    lua_pushinteger(state, line.grade);
    lua_setfield(state, -2, "grade");
    lua_rawseti(state, -2, ++index);
  }
}

void PushTransferEquipList(
    lua_State* state,
    const std::span<const user::SecondaryTransferEquip> equips) {
  lua_createtable(state, static_cast<int>(equips.size()), 0);
  int index = 0;
  for (const user::SecondaryTransferEquip& entry : equips) {
    const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(entry.item_id);
    const std::vector<game::item::PotentialLine> main_lines =
        item != nullptr
            ? game::item::DescribePotentialLines(entry.equip, *item, false)
            : std::vector<game::item::PotentialLine>{};
    const std::string_view summary =
        !main_lines.empty() ? std::string_view(main_lines.front().text)
                            : std::string_view{};
    const std::string sn = std::to_string(entry.sn);
    lua_createtable(state, 0, 6);
    lua_pushinteger(state, entry.position);
    lua_setfield(state, -2, "position");
    lua_pushinteger(state, entry.item_id);
    lua_setfield(state, -2, "itemId");
    lua_pushlstring(state, sn.data(), sn.size());
    lua_setfield(state, -2, "sn");
    lua_pushinteger(state, int32_t{entry.equip.GetGrade()});
    lua_setfield(state, -2, "mainGrade");
    lua_pushinteger(state, entry.equip.GetAdditionalGrade());
    lua_setfield(state, -2, "bonusGrade");
    lua_pushlstring(state, summary.data(), summary.size());
    lua_setfield(state, -2, "summary");
    lua_rawseti(state, -2, ++index);
  }
}

int PushSecondaryTransferRefusal(lua_State* state,
                                 const std::string_view reason) {
  lua_pushnil(state);
  lua_pushlstring(state, reason.data(), reason.size());
  return 2;
}

bool HasAnyPotentialState(const game::item::ItemSlotEquip& equip) {
  return equip.GetGrade() != 0 || equip.IsAdditionalOpt() ||
         !equip.IsAdditionalReleased();
}

}  // namespace

LONEMS_SCRIPT_METHOD(User, buyStoneShield, "(self) -> (number?, string)") {
  auto* state = args.state();
  auto& user = ResolveUser(self, state);
  const auto bought = user.item_upgrade().BuyStoneShield();
  if (!bought) {
    return PushSecondaryTransferRefusal(state, bought.error());
  }
  lua_pushinteger(state, *bought);
  lua_pushliteral(state, "");
  return 2;
}

LONEMS_SCRIPT_METHOD(
    User, listTransferableSecondaries,
    "(self, requirePotential: boolean) -> {{position: number, itemId: number, "
    "sn: string, mainGrade: number, bonusGrade: number, summary: string}}") {
  auto* state = args.state();
  const auto& user = ResolveUser(self, state);
  const auto list =
      user.item_upgrade().ListTransferableSecondaries(args.OptBool(1, false));
  PushTransferEquipList(state, list);
  return 1;
}

LONEMS_SCRIPT_METHOD(
    User, listTransferableStoneShields,
    "(self) -> {{position: number, itemId: number, sn: string, mainGrade: "
    "number, bonusGrade: number, summary: string}}") {
  auto* state = args.state();
  const auto& user = ResolveUser(self, state);
  const auto list = user.item_upgrade().ListTransferableStoneShields();
  PushTransferEquipList(state, list);
  return 1;
}

LONEMS_SCRIPT_METHOD(
    User, listEmptyStoneShields,
    "(self) -> {{position: number, itemId: number, sn: string, mainGrade: "
    "number, bonusGrade: number, summary: string}}") {
  auto* state = args.state();
  const auto& user = ResolveUser(self, state);
  const auto list = user.item_upgrade().ListEmptyStoneShields();
  PushTransferEquipList(state, list);
  return 1;
}

LONEMS_SCRIPT_METHOD(
    User, quoteSecondaryToStoneShield,
    "(self, position: number, sn: string, shieldPosition: number?, shieldSn: "
    "string?) -> ({secondaryId: number, secondarySn: string, mainGrade: "
    "number, mainLines: {{text: string, grade: number}}, bonusGrade: number, "
    "bonusLines: {{text: string, grade: number}}, price: number, "
    "usingExistingShield: boolean}?, string)") {
  auto* state = args.state();
  const auto& user = ResolveUser(self, state);
  const int32_t raw_position = args.CheckInt(1);
  const auto sn = ParseSecondaryTransferSn(args.CheckString(2));
  if (!std::in_range<int16_t>(raw_position) || !sn) {
    return PushSecondaryTransferRefusal(state, "secondary changed");
  }
  const auto target_shield = ParseOptionalTargetShield(args, 3);
  if (!target_shield) {
    return PushSecondaryTransferRefusal(state, target_shield.error());
  }
  const auto quote = user.item_upgrade().QuoteSecondaryToStoneShield(
      static_cast<int16_t>(raw_position), *sn, *target_shield);
  if (!quote) {
    return PushSecondaryTransferRefusal(state, quote.error());
  }
  const wz::ItemTemplate* item =
      wz::ItemInfo::Get().GetItem(quote->secondary.item_id);
  const std::string secondary_sn = std::to_string(quote->secondary.sn);
  lua_createtable(state, 0, 8);
  lua_pushinteger(state, quote->secondary.item_id);
  lua_setfield(state, -2, "secondaryId");
  lua_pushlstring(state, secondary_sn.data(), secondary_sn.size());
  lua_setfield(state, -2, "secondarySn");
  lua_pushinteger(state, int32_t{quote->secondary.equip.GetGrade()});
  lua_setfield(state, -2, "mainGrade");
  PushSecondaryTransferLines(
      state, item != nullptr ? game::item::DescribePotentialLines(
                                   quote->secondary.equip, *item, false)
                             : std::vector<game::item::PotentialLine>{});
  lua_setfield(state, -2, "mainLines");
  lua_pushinteger(state, quote->secondary.equip.GetAdditionalGrade());
  lua_setfield(state, -2, "bonusGrade");
  PushSecondaryTransferLines(
      state, item != nullptr ? game::item::DescribePotentialLines(
                                   quote->secondary.equip, *item, true)
                             : std::vector<game::item::PotentialLine>{});
  lua_setfield(state, -2, "bonusLines");
  lua_pushinteger(state, quote->price);
  lua_setfield(state, -2, "price");
  lua_pushboolean(state, static_cast<int>(quote->shield.has_value()));
  lua_setfield(state, -2, "usingExistingShield");
  lua_pushliteral(state, "");
  return 2;
}

LONEMS_SCRIPT_METHOD(User, transferSecondaryToStoneShield,
                     "(self, position: number, sn: string, shieldPosition: "
                     "number?, shieldSn: string?) -> (number?, string)") {
  auto* state = args.state();
  auto& user = ResolveUser(self, state);
  const int32_t raw_position = args.CheckInt(1);
  const auto sn = ParseSecondaryTransferSn(args.CheckString(2));
  if (!std::in_range<int16_t>(raw_position) || !sn) {
    return PushSecondaryTransferRefusal(state, "secondary changed");
  }
  const auto target_shield = ParseOptionalTargetShield(args, 3);
  if (!target_shield) {
    return PushSecondaryTransferRefusal(state, target_shield.error());
  }
  const auto result = user.item_upgrade().TransferSecondaryToStoneShield(
      static_cast<int16_t>(raw_position), *sn, *target_shield);
  if (!result) {
    return PushSecondaryTransferRefusal(state, result.error());
  }
  lua_pushinteger(state, *result);
  lua_pushliteral(state, "");
  return 2;
}

LONEMS_SCRIPT_METHOD(
    User, quoteStoneShieldToSecondary,
    "(self, shieldPosition: number, shieldSn: string, secondaryPosition: "
    "number, secondarySn: string) -> ({shieldPosition: number, shieldSn: "
    "string, shieldMainGrade: number, shieldMainLines: {{text: string, grade: "
    "number}}, shieldBonusGrade: number, shieldBonusLines: {{text: string, "
    "grade: number}}, secondaryId: number, secondarySn: string, "
    "secondaryHasPotential: boolean, price: number}?, string)") {
  auto* state = args.state();
  const auto& user = ResolveUser(self, state);
  const int32_t raw_shield_pos = args.CheckInt(1);
  const auto shield_sn = ParseSecondaryTransferSn(args.CheckString(2));
  const int32_t raw_secondary_pos = args.CheckInt(3);
  const auto secondary_sn = ParseSecondaryTransferSn(args.CheckString(4));
  if (!std::in_range<int16_t>(raw_shield_pos) || !shield_sn ||
      !std::in_range<int16_t>(raw_secondary_pos) || !secondary_sn) {
    return PushSecondaryTransferRefusal(state, "Stone Shield changed");
  }
  const auto quote = user.item_upgrade().QuoteStoneShieldToSecondary(
      static_cast<int16_t>(raw_shield_pos), *shield_sn,
      static_cast<int16_t>(raw_secondary_pos), *secondary_sn);
  if (!quote || !quote->shield) {
    return PushSecondaryTransferRefusal(
        state,
        quote ? std::string_view("Stone Shield changed") : quote.error());
  }
  const wz::ItemTemplate* secondary_item =
      wz::ItemInfo::Get().GetItem(quote->secondary.item_id);
  const std::string shield_sn_str = std::to_string(quote->shield->sn);
  const std::string secondary_sn_str = std::to_string(quote->secondary.sn);
  lua_createtable(state, 0, 10);
  lua_pushinteger(state, quote->shield->position);
  lua_setfield(state, -2, "shieldPosition");
  lua_pushlstring(state, shield_sn_str.data(), shield_sn_str.size());
  lua_setfield(state, -2, "shieldSn");
  lua_pushinteger(state, int32_t{quote->shield->equip.GetGrade()});
  lua_setfield(state, -2, "shieldMainGrade");
  PushSecondaryTransferLines(
      state, secondary_item != nullptr
                 ? game::item::DescribePotentialLines(quote->shield->equip,
                                                      *secondary_item, false)
                 : std::vector<game::item::PotentialLine>{});
  lua_setfield(state, -2, "shieldMainLines");
  lua_pushinteger(state, quote->shield->equip.GetAdditionalGrade());
  lua_setfield(state, -2, "shieldBonusGrade");
  PushSecondaryTransferLines(
      state, secondary_item != nullptr
                 ? game::item::DescribePotentialLines(quote->shield->equip,
                                                      *secondary_item, true)
                 : std::vector<game::item::PotentialLine>{});
  lua_setfield(state, -2, "shieldBonusLines");
  lua_pushinteger(state, quote->secondary.item_id);
  lua_setfield(state, -2, "secondaryId");
  lua_pushlstring(state, secondary_sn_str.data(), secondary_sn_str.size());
  lua_setfield(state, -2, "secondarySn");
  lua_pushboolean(
      state, static_cast<int>(HasAnyPotentialState(quote->secondary.equip)));
  lua_setfield(state, -2, "secondaryHasPotential");
  lua_pushinteger(state, quote->price);
  lua_setfield(state, -2, "price");
  lua_pushliteral(state, "");
  return 2;
}

LONEMS_SCRIPT_METHOD(
    User, transferStoneShieldToSecondary,
    "(self, shieldPosition: number, shieldSn: string, secondaryPosition: "
    "number, secondarySn: string) -> (boolean, string)") {
  auto* state = args.state();
  auto& user = ResolveUser(self, state);
  const int32_t raw_shield_pos = args.CheckInt(1);
  const auto shield_sn = ParseSecondaryTransferSn(args.CheckString(2));
  const int32_t raw_secondary_pos = args.CheckInt(3);
  const auto secondary_sn = ParseSecondaryTransferSn(args.CheckString(4));
  if (!std::in_range<int16_t>(raw_shield_pos) || !shield_sn ||
      !std::in_range<int16_t>(raw_secondary_pos) || !secondary_sn) {
    lua_pushboolean(state, 0);
    lua_pushliteral(state, "Stone Shield changed");
    return 2;
  }
  const auto result = user.item_upgrade().TransferStoneShieldToSecondary(
      static_cast<int16_t>(raw_shield_pos), *shield_sn,
      static_cast<int16_t>(raw_secondary_pos), *secondary_sn);
  if (!result) {
    lua_pushboolean(state, 0);
    lua_pushlstring(state, result.error().data(), result.error().size());
    return 2;
  }
  lua_pushboolean(state, 1);
  lua_pushliteral(state, "");
  return 2;
}

}  // namespace lonems::script
