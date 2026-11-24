#include <lua.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>

#include "account/account.h"
#include "game/character/timed_record.h"
#include "game/constants/character/timed_record_constants.h"
#include "game/constants/item/item_constants.h"
#include "game/donor/clone_item.h"
#include "game/donor/donor.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_upgrade.h"
#include "game/skill/heroes/phantom/steal.h"
#include "net/client_socket.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "script/binding/user.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/item_info.h"
#include "wz/skill_info.h"

namespace lonems::script {
namespace {

constexpr auto kDonorLifetime = game::character::TimedRecordPeriod::kLifetime;
constexpr uint8_t kMaxDonorSlots = 5;
constexpr int64_t kPermanentService = std::numeric_limits<int64_t>::max();
constexpr auto kDonorEquipTab = game::inventory::InventoryType::kEquip;

int64_t DonorServiceValue(const user::User& user, const std::string_view key,
                          const std::string_view scope) {
  if (scope == "character") {
    if (key == "pendant_slot") {
      return user.character_data().ex().equip_ext_expire;
    }
    if (key == "pet_vac") {
      return game::donor::PetVacExpiry(user);
    }
    if (key == "clone") {
      return game::donor::CloneRentalExpiry(user);
    }
    return game::character::GetTimedRecord(user.character_data().records(), key,
                                           kDonorLifetime,
                                           std::chrono::system_clock::now());
  }
  return user.account().ServiceExpiry(scope == "account"
                                          ? account::Account::kAllWorlds
                                          : user.character_data().world_id(),
                                      key);
}

void ApplyPurchasedSkill(user::User& user,
                         const game::donor::PurchasedSkill offer) {
  const int32_t id = game::donor::PurchasedSkillId(offer);
  const auto& character = user.character_data();
  const auto* old = character.GetSkillRecord(id);
  const auto previous = old != nullptr ? *old : game::character::SkillRecord{};
  user.donor().purchased_skills.reset();
  user.stat().RecalcStats();
  std::ignore = game::skill::PreparePurchasedStealSkill(user, id, true);
  const auto* current = character.GetSkillRecord(id);
  if (current != nullptr && previous.skill_id == current->skill_id &&
      previous.level == current->level &&
      previous.master_level == current->master_level &&
      previous.date_expire == current->date_expire) {
    user.socket().SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
        character, std::span(current, 1), false, false));
  }
}

bool BuyDonorService(user::User& user, const std::string_view key,
                     const std::string_view scope, const int32_t cost,
                     const int32_t minutes, const std::string_view currency) {
  if (cost <= 0 || minutes < 0 || minutes > 525600 || key.size() > 32 ||
      !game::character::IsValidTimedRecordKey(key) ||
      (scope != "account" && scope != "world" && scope != "character") ||
      (currency != "votePoint" && currency != "donationPoint")) {
    return false;
  }
  const bool pendant = key == "pendant_slot";
  const auto skill = game::donor::FindPurchasedSkill(key);
  if (skill && (scope != "character" || currency != "donationPoint" ||
                minutes != 0 || game::donor::HasPermanentSkill(user, *skill) ||
                !game::skill::PreparePurchasedStealSkill(
                    user, game::donor::PurchasedSkillId(*skill), false) ||
                wz::SkillInfo::Get().GetSkill(
                    game::donor::PurchasedSkillId(*skill)) == nullptr)) {
    return false;
  }
  if (key == "pet_vac") {
    return scope == "character" &&
           game::donor::BuyPetVac(user, cost, minutes, currency == "votePoint");
  }
  if (key == "clone") {
    return scope == "character" &&
           game::donor::BuyCloneSoda(user, cost, minutes,
                                     currency == "votePoint");
  }
  int64_t permanent = kPermanentService;
  if (skill) {
    permanent = game::donor::kPurchasedSkillReceipt;
  } else if (pendant) {
    permanent =
        util::FileTimeToUnixMillis(game::constants::kEquipExtPermanentFileTime);
  }
  const int64_t before = DonorServiceValue(user, key, scope);
  const int64_t now = util::NowUnixMillis();
  if (before >= permanent || (minutes == 0 && before > now && !pendant)) {
    return false;
  }
  const auto wall_clock = std::chrono::system_clock::now();
  if (!pendant && scope == "character" && before == 0) {
    const auto& records = user.character_data().records().timed_records;
    if (std::ranges::count_if(records, [&](const auto& row) {
          return game::character::IsLiveTimedRecord(row, wall_clock);
        }) >= static_cast<int64_t>(game::constants::kMaxTimedRecords)) {
      return false;
    }
  }
  const int64_t start = std::max(before, now);
  const int64_t duration = minutes * util::kMillisPerMinute;
  if (minutes > 0 && start > permanent - duration) {
    return false;
  }
  const int64_t after = minutes == 0 ? permanent : start + duration;
  user::ExchangePoints points;
  if (currency == "votePoint") {
    points.vote_point = -cost;
  } else {
    points.donation_point = -cost;
  }
  if (user.inventory().ExchangeItems({}, 0, false, points)) {
    return false;
  }
  if (scope != "character") {
    user.mutable_account().SetServiceExpiry(
        scope == "account" ? account::Account::kAllWorlds
                           : user.character_data().world_id(),
        key, after);
  } else if (!pendant) {
    const bool saved =
        user.quests().SetTimedRecord(key, kDonorLifetime, after, wall_clock);
    if (saved && skill) {
      ApplyPurchasedSkill(user, *skill);
    }
    return saved;
  }
  if (pendant) {
    user.inventory().SetEquipExtExpire(
        std::max(after, user.character_data().ex().equip_ext_expire));
  }
  user.MarkDirty();
  return true;
}

bool EligibleDonorSlot(const game::item::ItemSlotEquip& equip) {
  return equip.item.ruc == 0 && equip.GetIucUsed() >= 2 &&
         equip.donor_slots < kMaxDonorSlots && !equip.IsProtectedItem() &&
         !equip.IsVestige() && !equip.base.IsExpired(util::NowUnixMillis());
}

int32_t DonorSlotCost(const game::item::ItemSlotEquip& equip) {
  return equip.donor_slots > 2 ? 1000 : 500;
}

}  // namespace

LONEMS_SCRIPT_METHOD(User, hasDonorService,
                     "(self, key: string, scope: string) -> boolean") {
  auto& user = ResolveUser(self, args.state());
  const auto key = args.CheckString(1);
  const auto scope = args.CheckString(2);
  const auto skill = game::donor::FindPurchasedSkill(key);
  return args.Return((scope == "character" && skill &&
                      game::donor::HasPermanentSkill(user, *skill)) ||
                     DonorServiceValue(user, key, scope) >
                         util::NowUnixMillis());
}

LONEMS_SCRIPT_METHOD(User, buyDonorService,
                     "(self, key: string, scope: string, cost: number, "
                     "minutes: number?, currency: string?) -> boolean") {
  return args.Return(
      BuyDonorService(ResolveUser(self, args.state()), args.CheckString(1),
                      args.CheckString(2), args.CheckInt(3), args.OptInt(4, 0),
                      args.OptString(5).value_or("donationPoint")));
}

LONEMS_SCRIPT_METHOD(User, bindDonorSkill,
                     "(self, key: string, funcKey: number) -> boolean") {
  auto& user = ResolveUser(self, args.state());
  const auto offer = game::donor::FindPurchasedSkill(args.CheckString(1));
  const int32_t func_key = args.CheckInt(2);
  return args.Return(offer && func_key > 0 &&
                     game::donor::BindPurchasedSkill(
                         user, *offer, static_cast<size_t>(func_key)));
}

LONEMS_SCRIPT_METHOD(User, donorSkillMemory,
                     "(self, key: string, prepare: boolean?) -> string") {
  auto& user = ResolveUser(self, args.state());
  const auto offer = game::donor::FindPurchasedSkill(args.CheckString(1));
  const bool prepare = args.OptBool(2, false);
  if (!offer || (prepare && !game::donor::OwnsPurchasedSkill(user, *offer))) {
    return args.Return(
        std::string_view("This character has no purchase for that skill."));
  }
  const auto result = game::skill::PreparePurchasedStealSkill(
      user, game::donor::PurchasedSkillId(*offer), prepare);
  if (!result) {
    return args.Return(result.error());
  }
  return args.Return(std::string_view(*result && !prepare ? "prepare" : ""));
}

LONEMS_SCRIPT_METHOD(User, donorEquipSlots,
                     "(self, predecessor: number?) -> {{itemId: number, "
                     "position: number, sn: string, cost: number}}") {
  lua_State* state = args.state();
  const auto& bag =
      ResolveUser(self, state).character_data().inventory(kDonorEquipTab);
  const int32_t predecessor = args.OptInt(1, 0);
  lua_createtable(state, 0, 0);
  int index = 0;
  for (int16_t pos = 1; std::cmp_less_equal(pos, bag.slot_count()); ++pos) {
    const auto* slot = bag.Find(pos);
    if (slot == nullptr || bag.held(pos) != 0) {
      continue;
    }
    const auto* equip = std::get_if<game::item::ItemSlotEquip>(&slot->item);
    if (equip == nullptr || equip->IsProtectedItem() || equip->IsVestige() ||
        equip->base.IsExpired(util::NowUnixMillis()) ||
        (predecessor != 0 ? (equip->base.item_id != predecessor ||
                             equip->base.date_expire != 0)
                          : !EligibleDonorSlot(*equip))) {
      continue;
    }
    lua_createtable(state, 0, 4);
    lua_pushinteger(state, equip->base.item_id);
    lua_setfield(state, -2, "itemId");
    lua_pushinteger(state, pos);
    lua_setfield(state, -2, "position");
    const auto sn = std::to_string(slot->sn);
    lua_pushlstring(state, sn.data(), sn.size());
    lua_setfield(state, -2, "sn");
    lua_pushinteger(state, DonorSlotCost(*equip));
    lua_setfield(state, -2, "cost");
    lua_rawseti(state, -2, ++index);
  }
  return 1;
}

LONEMS_SCRIPT_METHOD(
    User, addDonorSlot,
    "(self, position: number, sn: string, cost: number) -> boolean") {
  auto& user = ResolveUser(self, args.state());
  const int32_t pos = args.CheckInt(1);
  const auto& bag = user.character_data().inventory(kDonorEquipTab);
  if (pos < 1 || std::cmp_greater(pos, bag.slot_count()) ||
      bag.held(static_cast<int16_t>(pos)) != 0) {
    return args.Return(false);
  }
  const auto target = user.item_upgrade().FindUpgradeTarget(pos);
  if (!target || target->equip.sn != util::ParseInt64(args.CheckString(2)) ||
      !EligibleDonorSlot(target->equip) ||
      args.CheckInt(3) != DonorSlotCost(target->equip) ||
      user.inventory().ExchangeItems(
          {}, 0, false, {.donation_point = -DonorSlotCost(target->equip)})) {
    return args.Return(false);
  }
  auto updated = target->equip;
  ++updated.item.ruc;
  ++updated.donor_slots;
  user.item_upgrade().ApplyEquipUpgrade({}, static_cast<int16_t>(pos), &updated,
                                        false);
  return args.Return(true);
}

LONEMS_SCRIPT_METHOD(User, buyDonorEquip,
                     "(self, itemId: number, price: number, stats: number, "
                     "attack: number, slots: number?, predecessor: number?, "
                     "position: number?, sn: string?) -> boolean") {
  auto& user = ResolveUser(self, args.state());
  const int32_t id = args.CheckInt(1);
  const int32_t price = args.CheckInt(2);
  const int32_t stat = args.CheckInt(3);
  const int32_t attack = args.CheckInt(4);
  const int32_t slots = args.OptInt(5, 0);
  const int32_t predecessor = args.OptInt(6, 0);
  const auto* source = wz::ItemInfo::Get().GetItem(id);
  if (price <= 0 || stat < 0 || stat > 50 || attack < 0 || attack > 20 ||
      slots < 0 || slots > 9 || source == nullptr ||
      wz::ItemInfo::Get().GetEquipItem(*source) == nullptr) {
    return args.Return(false);
  }
  auto grant = game::item::MakeItem(*source, id, 1, 0, 0);
  auto& equip = std::get<game::item::ItemSlotEquip>(grant);
  if (slots != 0) {
    equip.item.ruc = static_cast<uint8_t>(slots);
  }
  if (stat > 0) {
    equip.item.str = equip.item.dex = equip.item.int_ = equip.item.luk =
        static_cast<int16_t>(stat);
    equip.item.pad = equip.item.mad = static_cast<int16_t>(attack);
  }
  game::inventory::PlanBuilder plan(user.character_data());
  if (predecessor != 0) {
    const int32_t pos = args.CheckInt(7);
    const auto& bag = user.character_data().inventory(kDonorEquipTab);
    if (pos < 1 || std::cmp_greater(pos, bag.slot_count()) ||
        bag.held(static_cast<int16_t>(pos)) != 0) {
      return args.Return(false);
    }
    const auto target = user.item_upgrade().FindUpgradeTarget(pos);
    if (!target || target->equip.base.item_id != predecessor ||
        target->equip.sn != util::ParseInt64(args.CheckString(8)) ||
        target->equip.IsProtectedItem() || target->equip.IsVestige() ||
        target->equip.base.date_expire != 0) {
      return args.Return(false);
    }
    equip = target->equip;
    equip.base.item_id = id;
    equip.base.date_expire = 0;
    const int32_t added = std::max(0, source->tuc() - target->equip_item.tuc());
    equip.item.ruc =
        static_cast<uint8_t>(std::min(255, equip.item.ruc + added));
    plan.RemoveAt(kDonorEquipTab, static_cast<int16_t>(pos), predecessor, 1);
  }
  plan.Add(id, 1, 0);
  auto change = plan.Finish(user.inventory().available_item_sns());
  if (!change) {
    return args.Return(false);
  }
  if (equip.sn == 0) {
    auto serial = user.inventory().TakeSerialNumber();
    if (!serial) {
      return args.Return(false);
    }
    equip.sn = *serial;
    if (source->cash() != 0) {
      equip.base.cash_item_sn = *serial;
    }
  }
  if (user.inventory().ExchangeItems({}, 0, false,
                                     {.donation_point = -price})) {
    return args.Return(false);
  }
  const game::inventory::InventoryItem restored{.sn = equip.sn,
                                                .item = std::move(grant)};
  user.inventory().ApplyInventoryChange(*change, false, nullptr,
                                        std::span(&restored, 1));
  return args.Return(true);
}

}  // namespace lonems::script
