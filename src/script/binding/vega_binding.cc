#include <algorithm>
#include <cstdint>
#include <optional>
#include <string_view>
#include <variant>

#include "game/character/character_data.h"
#include "game/inventory/inventory_change.h"
#include "game/item/equipment_enchant.h"
#include "game/item/item.h"
#include "game/item/item_upgrade.h"
#include "script/binding/service_item.h"
#include "script/binding/user.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/item_info.h"

namespace lonems::script {
namespace {

using game::inventory::InventoryItem;
using game::inventory::InventoryType;
using game::item::ItemSlotEquip;

constexpr int32_t kPlatinumScissors = 5520001;
constexpr std::string_view kVegaItemMoved = "That item is no longer available.";

std::optional<int32_t> VegaSpell(const std::string_view action) {
  if (action == "spell10") {
    return game::item::kVegaSpell10;
  }
  if (action == "spell60") {
    return game::item::kVegaSpell60;
  }
  if (action == "slate") {
    return 0;
  }
  return std::nullopt;
}

int32_t VegaEquipOption(const user::User& user, const std::string_view action,
                        const InventoryItem& slot, const int32_t material_id) {
  const auto* equip = std::get_if<ItemSlotEquip>(&slot.item);
  if (equip == nullptr || equip->IsProtectedItem() ||
      equip->IsVestige() != (action == "restore")) {
    return 0;
  }
  const int32_t id = equip->base.item_id;
  const auto& items = wz::ItemInfo::Get();
  const auto* item = items.GetItem(id);
  if (item == nullptr) {
    return 0;
  }
  const auto& character = user.character_data();
  const game::item::UpgradeTarget target{.equip = *equip, .equip_item = *item};
  if (action == "restore") {
    return std::max(item->req_level(), 1) * 40'000 +
           (item->superior_eqp() != 0 ? 500'000 : 0);
  }
  if (action == "enchant") {
    return user.item_upgrade().QuoteVegaEnhance(target, material_id, false) ? id
                                                                            : 0;
  }
  if (action == "reset") {
    return equip->option.chuc != 0 ? id : 0;
  }
  if (action == "owner") {
    return !equip->title.empty() &&
                   equip->title == character.character_stat().character_name
               ? id
               : 0;
  }
  if (action == "gender") {
    const auto* twin = items.GetOtherGenderEquip(id);
    return twin != nullptr &&
                   (twin->only_() == 0 || game::inventory::GetItemCount(
                                              character, twin->item_id()) == 0)
               ? twin->item_id()
               : 0;
  }
  const auto* material =
      items.GetItem(action == "scissors" && material_id == 0 ? kPlatinumScissors
                                                             : material_id);
  if (material == nullptr) {
    return 0;
  }
  if (action == "anvil") {
    return game::item::ItemSubType(id) ==
                       game::item::ItemSubType(material_id) &&
                   equip->LookItemId() != material_id
               ? material_id
               : 0;
  }
  if (action == "scissors") {
    return material->item_id() == kPlatinumScissors &&
                   !game::item::CheckKarmaScissors(slot.item, *item,
                                                   material->karma(), true)
               ? id
               : 0;
  }
  const auto spell = VegaSpell(action);
  return spell && game::item::GetVegaScrollSuccess(*material, *spell) &&
                 !game::item::CheckModifyEquipItem(*material, false, target)
             ? id
             : 0;
}

}  // namespace

LONEMS_SCRIPT_METHOD(User, vegaScroll,
                     "(self, action: string, itemId: number) -> boolean") {
  static_cast<void>(ResolveUser(self, args.state()));
  const auto spell = VegaSpell(args.CheckString(1));
  const auto* item = wz::ItemInfo::Get().GetItem(args.CheckInt(2));
  return args.Return(spell && item != nullptr &&
                     game::item::GetVegaScrollSuccess(*item, *spell));
}

LONEMS_SCRIPT_METHOD(
    User, vegaEnhanceQuote,
    "(self, position: number, sn: string, scrollId: number, fever: boolean) -> "
    "{stars: number, meso: number, cash: number, success: number, destroy: "
    "number, fever: boolean, gains: {number}}?") {
  auto* state = args.state();
  const auto& user = ResolveUser(self, state);
  const auto* slot = ServiceItem(user, InventoryType::kEquip, args, 1);
  if (slot == nullptr) {
    return 0;
  }
  const auto target = user.item_upgrade().FindUpgradeTarget(slot->position);
  if (!target) {
    return 0;
  }
  const auto quote = user.item_upgrade().QuoteVegaEnhance(
      *target, args.CheckInt(3), args.OptBool(4, false));
  if (!quote) {
    return 0;
  }
  lua_createtable(state, 0, 7);
  lua_pushinteger(state, quote->stars);
  lua_setfield(state, -2, "stars");
  lua_pushnumber(state, static_cast<double>(quote->meso));
  lua_setfield(state, -2, "meso");
  lua_pushinteger(state, quote->cash);
  lua_setfield(state, -2, "cash");
  lua_pushinteger(state, quote->success);
  lua_setfield(state, -2, "success");
  lua_pushinteger(state, quote->destroy_on_failure);
  lua_setfield(state, -2, "destroy");
  lua_pushboolean(state, static_cast<int>(quote->fever_available));
  lua_setfield(state, -2, "fever");
  const auto gain = game::item::GetHyperUpgradeStepStats(
      target->equip, target->equip_item, quote->stars);
  lua_createtable(state, static_cast<int>(gain.values.size()), 0);
  int index = 0;
  for (const int32_t value : gain.values) {
    lua_pushinteger(state, value);
    lua_rawseti(state, -2, ++index);
  }
  lua_setfield(state, -2, "gains");
  return 1;
}

LONEMS_SCRIPT_METHOD(User, vegaEquipOption,
                     "(self, action: string, position: number, sn: string, "
                     "materialId: number) -> number") {
  const user::User& user = ResolveUser(self, args.state());
  const auto* slot = ServiceItem(user, InventoryType::kEquip, args, 2);
  return args.Return(
      slot != nullptr
          ? VegaEquipOption(user, args.CheckString(1), *slot, args.CheckInt(4))
          : 0);
}

LONEMS_SCRIPT_METHOD(User, useVegaService,
                     "(self, action: string, position: number, sn: string, "
                     "itemId: number, cash: number, materialPosition: number?, "
                     "materialSn: string?, materialId: number?, fever: "
                     "boolean?, stars: number?, meso: number?) -> string") {
  const auto action = args.CheckString(1);
  user::User& user = ResolveUser(self, args.state());
  const auto* target = ServiceItem(user, InventoryType::kEquip, args, 2);
  const int32_t price = args.CheckInt(5);
  const int32_t target_id = args.CheckInt(4);
  const int32_t material_id = args.OptInt(8, 0);
  if (target == nullptr ||
      game::item::Base(target->item).item_id != target_id || price < 0 ||
      user.character_data().character_stat().hp <= 0) {
    return args.Return(kVegaItemMoved);
  }
  const int32_t result_id = VegaEquipOption(user, action, *target, material_id);
  if (result_id == 0) {
    return args.Return(
        std::string_view("That equipment is no longer eligible."));
  }
  const auto position = target->position;
  const InventoryItem* material = nullptr;
  if (material_id != 0) {
    const auto tab = game::item::GetInventoryType(material_id);
    if (!tab || args.IsNone(6) || args.IsNone(7)) {
      return args.Return(kVegaItemMoved);
    }
    material = ServiceItem(user, *tab, args, 6);
    if (material == nullptr ||
        game::item::Base(material->item).item_id != material_id) {
      return args.Return(kVegaItemMoved);
    }
    if (const auto* donor = std::get_if<ItemSlotEquip>(&material->item);
        donor != nullptr && donor->IsVestige()) {
      return args.Return(
          std::string_view("Equipment traces cannot supply an appearance."));
    }
  }
  if (const auto spell = VegaSpell(action); spell && material != nullptr) {
    return args.Return(user.item_upgrade().UseVegaScroll(
        {.scroll_position = material->position,
         .scroll_id = material_id,
         .equip_position = position},
        *spell));
  }
  if (action == "enchant" && material != nullptr) {
    return args.Return(user.item_upgrade().VegaEnhance(
        {.scroll_position = material->position,
         .scroll_id = material_id,
         .equip_position = position},
        args.OptBool(9, false), args.OptInt(10, -1), args.CheckInt64(11),
        price));
  }
  auto updated = std::get<ItemSlotEquip>(target->item);
  game::inventory::InventoryChange change;
  if (action == "scissors") {
    if (material != nullptr) {
      const auto* scissors =
          std::get_if<game::item::ItemSlotBundle>(&material->item);
      const auto used = game::inventory::PlanUse(
          user.character_data(), InventoryType::kCash, material->position,
          material_id, 1, util::NowUnixMillis());
      if (scissors == nullptr ||
          (scissors->attribute & game::item::kProtectedAttribute) != 0 ||
          !used) {
        return args.Return(kVegaItemMoved);
      }
      change = *used;
    } else if (price <= 0) {
      return args.Return(kVegaItemMoved);
    }
    auto cut = target->item;
    game::item::ApplyKarmaScissors(cut);
    if (target_id == game::item::kGreedPendant) {
      game::item::SetStorable(cut, false);
      std::get<ItemSlotEquip>(cut).item.attribute |=
          game::item::kAccountShareTagAttribute;
    }
    updated = std::get<ItemSlotEquip>(std::move(cut));
  } else if (action == "restore" || action == "reset") {
    if (action == "restore" && price != result_id) {
      return args.Return(std::string_view("The restoration fee has changed."));
    }
    updated.item.special_attribute &= ~game::item::kVestigeSpecialAttribute;
    updated.option.chuc = 0;
    updated.item.item_state &= ~(game::item::kHyperUpgradeItemState |
                                 game::item::kAmazingHyperUpgradeItemStates);
  } else if (action == "owner") {
    updated.title.clear();
  } else if (action == "gender") {
    updated.base.item_id = result_id;
  } else if (action != "anvil" || material == nullptr ||
             !updated.SetLookItemId(result_id)) {
    return args.Return(std::string_view("That service cannot be applied."));
  }
  if (price > 0 &&
      user.inventory().ExchangeItems({}, 0, false, {.maple_point = -price})) {
    return args.Return(std::string_view(
        "You do not have enough Cash to complete this service."));
  }
  user.item_upgrade().ApplyEquipUpgrade(change, position, &updated, false);
  util::LogInfo("[Script] {} Vega {} equip {} in slot {} for {} Cash",
                user.character_id(), action, target_id, position, price);
  return args.Return(std::string_view("Your equipment has been updated."));
}

}  // namespace lonems::script
