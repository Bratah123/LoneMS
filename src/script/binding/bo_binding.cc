#include <lua.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "account/account.h"
#include "db/account_repository.h"
#include "game/character/character_data.h"
#include "game/constants/item/nebulite_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item_slot.h"
#include "game/item/nebulite.h"
#include "game/skill/skill_id.h"
#include "game/stat/real_equip.h"
#include "script/binding/service_item.h"
#include "script/binding/user.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/item_option_info.h"
#include "wz/string_info.h"

namespace lonems::script {
namespace {

using game::constants::NebuliteGrade;
using game::inventory::InventoryItem;
using game::inventory::InventoryType;

const InventoryItem* AvailableServiceItem(const user::User& user,
                                          const InventoryType tab,
                                          const int32_t position,
                                          const int64_t now) {
  const auto& inventory = user.character_data().inventory(tab);
  if (position <= 0 || std::cmp_greater(position, inventory.slot_count())) {
    return nullptr;
  }
  const auto index = static_cast<int16_t>(position);
  const auto* slot = inventory.Find(index);
  if (slot == nullptr || inventory.held(index) != 0 ||
      game::item::Base(slot->item).IsExpired(now)) {
    return nullptr;
  }
  return slot;
}

void PushServiceItem(lua_State* state, const InventoryItem& slot) {
  lua_createtable(state, 0, 4);
  lua_pushinteger(state, slot.position);
  lua_setfield(state, -2, "position");
  lua_pushinteger(state, game::item::Base(slot.item).item_id);
  lua_setfield(state, -2, "itemId");
  const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&slot.item);
  lua_pushinteger(state, bundle != nullptr ? bundle->number : 1);
  lua_setfield(state, -2, "count");
  const std::string sn = std::to_string(slot.sn);
  lua_pushlstring(state, sn.data(), sn.size());
  lua_setfield(state, -2, "sn");
}

bool CanVisitBo(const user::User& user) {
  const auto* field = user.field();
  return field != nullptr && field->rng() != nullptr &&
         user.character_data().character_stat().hp > 0 &&
         field->field_template().field_type() != game::stat::kFieldTypePvp &&
         !game::item::IsHubsvrCoreField(field->field_id());
}

int32_t BoNebuliteId(const InventoryItem* slot) {
  if (slot == nullptr) {
    return 0;
  }
  const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&slot->item);
  if (bundle == nullptr || bundle->number == 0 || bundle->base.IsCashItem() ||
      (bundle->attribute & game::item::kProtectedAttribute) != 0 ||
      wz::ItemOptionInfo::Get().GetNebulite(bundle->base.item_id) == nullptr) {
    return 0;
  }
  return bundle->base.item_id;
}

game::character::Gender BoEquipGender(const user::User& user) {
  return static_cast<game::character::Gender>(
      user.character_data().character_stat().gender);
}

struct BoCubePayment {
  int32_t maple_points = 0;
  int16_t cube_position = 0;
};

BoCubePayment GetBoCubePayment(const user::User& user,
                               const NebuliteGrade grade) {
  const auto& cash = user.character_data().inventory(InventoryType::kCash);
  const int64_t now = util::NowUnixMillis();
  BoCubePayment payment{.maple_points =
                            grade == NebuliteGrade::kS ? 21'000 : 7'000};
  for (int16_t position = 1; std::cmp_less_equal(position, cash.slot_count());
       ++position) {
    const auto* slot = cash.Find(position);
    const auto* cube =
        slot == nullptr ? nullptr
                        : std::get_if<game::item::ItemSlotBundle>(&slot->item);
    if (cube == nullptr ||
        cube->base.item_id != game::constants::kAlienCubeItemId ||
        cube->number == 0 || cube->base.IsExpired(now)) {
      continue;
    }
    payment.maple_points = 0;
    if (cash.held(position) == 0 &&
        (cube->attribute & game::item::kProtectedAttribute) == 0) {
      payment.cube_position = position;
      break;
    }
  }
  return payment;
}

}  // namespace

const InventoryItem* ServiceItem(const user::User& user,
                                 const InventoryType tab,
                                 const ScriptArgs& args,
                                 const int position_index) {
  const auto* slot = AvailableServiceItem(
      user, tab, args.CheckInt(position_index), util::NowUnixMillis());
  const auto text = args.CheckString(position_index + 1);
  if (slot == nullptr ||
      text.size() > std::numeric_limits<int64_t>::digits10 + 1U ||
      util::ParseInt64(text) != slot->sn) {
    return nullptr;
  }
  return slot;
}

LONEMS_SCRIPT_METHOD(User, serviceItems,
                     "(self, tab: number) -> {{position: number, itemId: "
                     "number, sn: string, count: number}}") {
  auto* state = args.state();
  const auto& user = ResolveUser(self, state);
  const int32_t value = args.CheckInt(1);
  lua_createtable(state, 0, 0);
  if (std::cmp_less(value, std::to_underlying(InventoryType::kEquip)) ||
      std::cmp_greater(value, std::to_underlying(InventoryType::kCash))) {
    return 1;
  }
  const auto tab = static_cast<InventoryType>(value);
  const int64_t now = util::NowUnixMillis();
  int index = 0;
  for (int32_t pos = 1; std::cmp_less_equal(
           pos, user.character_data().inventory(tab).slot_count());
       ++pos) {
    if (const auto* slot = AvailableServiceItem(user, tab, pos, now)) {
      PushServiceItem(state, *slot);
      lua_rawseti(state, -2, ++index);
    }
  }
  return 1;
}

LONEMS_SCRIPT_METHOD(User, boFusionFee,
                     "(self, itemId: number) -> (number, number)") {
  const auto fee =
      game::item::GetFusionFee(game::item::GetNebuliteGrade(args.CheckInt(1)));
  lua_pushinteger(args.state(), fee ? static_cast<int32_t>(fee->money) : 0);
  lua_pushinteger(args.state(), fee ? fee->tickets : 0);
  return 2;
}

LONEMS_SCRIPT_METHOD(User, boCubePrice, "(self, itemId: number) -> number") {
  const auto payment =
      GetBoCubePayment(ResolveUser(self, args.state()),
                       game::item::GetNebuliteGrade(args.CheckInt(1)));
  return args.Return(payment.maple_points);
}

LONEMS_SCRIPT_METHOD(
    User, boCube,
    "(self, position: number, sn: string, quotedPrice: number) -> "
    "({position: number, itemId: number, sn: string, count: number}?, "
    "string)") {
  auto& user = ResolveUser(self, args.state());
  const auto refuse = [&](const std::string_view reason) {
    lua_pushnil(args.state());
    lua_pushlstring(args.state(), reason.data(), reason.size());
    return 2;
  };
  const auto* slot = ServiceItem(user, InventoryType::kInstall, args, 1);
  const int32_t id = BoNebuliteId(slot);
  if (slot == nullptr || id == 0 || !CanVisitBo(user)) {
    return refuse("That nebulite is no longer available.");
  }
  const auto payment = GetBoCubePayment(user, game::item::GetNebuliteGrade(id));
  const int32_t price = payment.maple_points;
  if (price != args.CheckInt(3)) {
    return refuse(
        "Your Alien Cube supply changed. Please choose the nebulite again.");
  }
  if (user.account().maple_point() < price) {
    return refuse("You don't have enough Maple Points.");
  }
  game::inventory::PlanBuilder plan(user.character_data());
  if (price == 0) {
    if (payment.cube_position == 0) {
      return refuse("You have an Alien Cube, but it cannot be used right now.");
    }
    plan.RemoveAt(InventoryType::kCash, payment.cube_position,
                  game::constants::kAlienCubeItemId, 1);
  }
  const auto& bag = user.character_data().inventory(InventoryType::kInstall);
  if (game::item::SlotNumber(slot->item) > 1 &&
      game::inventory::GetEmptySlotCount(bag) == 0) {
    return refuse("Please make room in your Set-up inventory and try again.");
  }
  const int32_t rolled = game::item::RollBoAlienCube(id, *user.field()->rng());
  if (rolled == 0) {
    return refuse("No nebulite of that grade could be found.");
  }
  plan.RemoveAt(InventoryType::kInstall, slot->position, id, 1);
  plan.Add(rolled, 1, game::item::Base(slot->item).date_expire);
  const size_t available = user.inventory().available_item_sns();
  const bool needs_charge_serial =
      price > 0 &&
      !user.account().CanAppendCharge(db::CashCurrency::kMaplePoint, 0, -price);
  const auto change = plan.Finish(
      needs_charge_serial && available > 0 ? available - 1 : available);
  if (!change ||
      (price > 0 && !user.inventory().IncMaplePoint(-price, false))) {
    return refuse("Please make room in your Set-up inventory and try again.");
  }
  const int16_t position = change->operations().back().position;
  user.inventory().ApplyInventoryChange(*change, false);
  const auto* result =
      user.character_data().inventory(InventoryType::kInstall).Find(position);
  PushServiceItem(args.state(), *result);
  const auto* entry = wz::StringInfo::Get().items().Find(rolled);
  const std::string_view detail =
      entry != nullptr ? entry->detail : std::string_view{};
  lua_pushlstring(args.state(), detail.data(), detail.size());
  util::LogDebug(
      "[Script] Bo rerolled {} into {} on {}: cube slot {}, Maple Points {}",
      id, rolled, user.character_id(), payment.cube_position, price);
  return 2;
}

LONEMS_SCRIPT_METHOD(User, boFuse,
                     "(self, first: number, firstSn: string, second: number, "
                     "secondSn: string) -> number") {
  auto& user = ResolveUser(self, args.state());
  const auto* first = ServiceItem(user, InventoryType::kInstall, args, 1);
  const auto* second = ServiceItem(user, InventoryType::kInstall, args, 3);
  const int32_t a = BoNebuliteId(first);
  const int32_t b = BoNebuliteId(second);
  const auto grade = game::item::GetNebuliteGrade(a);
  const auto fee = game::item::GetFusionFee(grade);
  const auto* skill = user.character_data().GetSkillRecord(
      game::skill::SkillIdValue(game::skill::SkillId::kCommonNebuliteFusion));
  if (first == nullptr || second == nullptr || !fee ||
      grade != game::item::GetNebuliteGrade(b) || !CanVisitBo(user) ||
      skill == nullptr || skill->level < 1 ||
      user.character_data().character_stat().money < fee->money) {
    return args.Return(0);
  }
  const int32_t from_first = first == second ? 2 : 1;
  const int32_t first_count = game::item::SlotNumber(first->item);
  if (first_count < from_first ||
      (first_count > from_first && game::item::SlotNumber(second->item) > 1 &&
       game::inventory::GetEmptySlotCount(
           user.character_data().inventory(InventoryType::kInstall)) == 0)) {
    return args.Return(0);
  }
  game::inventory::PlanBuilder plan(user.character_data());
  plan.RemoveAt(InventoryType::kInstall, first->position, a, 1);
  plan.RemoveAt(InventoryType::kInstall, second->position, b, 1);
  if (fee->tickets > 0) {
    using game::constants::kPremiumFusionTicketItemId;
    const auto used = game::inventory::RemoveItemAcrossStacks(
        user.character_data(), kPremiumFusionTicketItemId, fee->tickets,
        util::NowUnixMillis());
    if (!used) {
      return args.Return(0);
    }
    for (const auto& op : used->operations()) {
      const auto* old = user.character_data().GetItem(op.tab, op.position);
      const auto& bundle = std::get<game::item::ItemSlotBundle>(*old);
      plan.RemoveAt(op.tab, op.position, kPremiumFusionTicketItemId,
                    bundle.number - static_cast<int32_t>(op.value));
    }
  }
  const int32_t rolled =
      game::item::RollNebuliteFusion(a, b, *user.field()->rng());
  if (rolled == 0) {
    return args.Return(0);
  }
  plan.Add(rolled, 1, 0);
  const auto change = plan.Finish(user.inventory().available_item_sns());
  if (!change ||
      (fee->money > 0 && !user.inventory().IncMoney(-fee->money, false))) {
    return args.Return(0);
  }
  user.inventory().ApplyInventoryChange(*change, false);
  return args.Return(rolled);
}

LONEMS_SCRIPT_METHOD(
    User, boSocketFits,
    "(self, position: number, sn: string, nebuliteId: number?) -> boolean") {
  const auto& user = ResolveUser(self, args.state());
  const auto* slot = ServiceItem(user, InventoryType::kEquip, args, 1);
  if (slot == nullptr) {
    return args.Return(false);
  }
  const auto target = user.item_upgrade().FindUpgradeTarget(slot->position);
  const int32_t id = args.OptInt(3, 0);
  return args.Return(
      target &&
      !(id == 0 ? game::item::CheckNebuliteDiffuse(*target, BoEquipGender(user))
                : game::item::CheckNebuliteMount(*target, BoEquipGender(user),
                                                 id)));
}

LONEMS_SCRIPT_METHOD(User, boMount,
                     "(self, equip: number, equipSn: string, nebulite: number, "
                     "nebuliteSn: string) -> boolean") {
  auto& user = ResolveUser(self, args.state());
  const auto* equip = ServiceItem(user, InventoryType::kEquip, args, 1);
  const auto* neb = ServiceItem(user, InventoryType::kInstall, args, 3);
  const int32_t id = BoNebuliteId(neb);
  if (equip == nullptr || neb == nullptr || id == 0 || !CanVisitBo(user)) {
    return args.Return(false);
  }
  const auto target = user.item_upgrade().FindUpgradeTarget(equip->position);
  const auto use = game::inventory::PlanRemoveAt(
      user.character_data(), InventoryType::kInstall, neb->position, id, 1,
      util::NowUnixMillis());
  if (!target || !use ||
      game::item::CheckNebuliteMount(*target, BoEquipGender(user), id)) {
    return args.Return(false);
  }
  auto updated = target->equip;
  game::item::MountNebulite(updated, id);
  user.item_upgrade().ApplyEquipUpgrade(*use, equip->position, &updated, false);
  return args.Return(true);
}

LONEMS_SCRIPT_METHOD(User, boDiffuse,
                     "(self, position: number, sn: string) -> boolean") {
  auto& user = ResolveUser(self, args.state());
  const auto* equip = ServiceItem(user, InventoryType::kEquip, args, 1);
  if (equip == nullptr || !CanVisitBo(user)) {
    return args.Return(false);
  }
  const auto target = user.item_upgrade().FindUpgradeTarget(equip->position);
  const auto use = game::inventory::RemoveItemAcrossStacks(
      user.character_data(), game::constants::kNebuliteDiffuserItemId, 1,
      util::NowUnixMillis());
  if (!target || !use ||
      game::item::CheckNebuliteDiffuse(*target, BoEquipGender(user))) {
    return args.Return(false);
  }
  auto updated = target->equip;
  game::item::EmptySocket(updated);
  user.item_upgrade().ApplyEquipUpgrade(*use, equip->position, &updated, false);
  return args.Return(true);
}

LONEMS_SCRIPT_METHOD(
    User, boDiscard,
    "(self, position: number, sn: string, count: number) -> boolean") {
  auto& user = ResolveUser(self, args.state());
  const auto* neb = ServiceItem(user, InventoryType::kInstall, args, 1);
  const auto id = BoNebuliteId(neb);
  if (neb == nullptr || id == 0 || !CanVisitBo(user)) {
    return args.Return(false);
  }
  const auto used = game::inventory::PlanRemoveAt(
      user.character_data(), InventoryType::kInstall, neb->position, id,
      args.CheckInt(3), util::NowUnixMillis());
  if (!used) {
    return args.Return(false);
  }
  user.inventory().ApplyInventoryChange(*used, false);
  return args.Return(true);
}

}  // namespace lonems::script
