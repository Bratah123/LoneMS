#include "game/shop/shop.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <expected>
#include <filesystem>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <toml++/toml.hpp>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/constants/character/level_constants.h"
#include "game/constants/instance/party_quest_constants.h"
#include "game/constants/item/item_constants.h"
#include "game/constants/item/shop_constants.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/item/potential.h"
#include "game/quest/quest_demand.h"
#include "util/find.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "util/toml_reader.h"
#include "wz/item_info.h"
#include "wz/mob_info.h"
#include "wz/npc_info.h"
#include "wz/quest_info.h"

namespace lonems::game::shop {

namespace {

// CShopDlg::SetShopDlg 0xC629E0 reads a u16 item count
constexpr size_t kMaxShopItems = std::numeric_limits<uint16_t>::max();
// StringPool 10370: "The meso cap per sale is 2,000,000,000."
constexpr int64_t kSellLimitPriceAtOnetime = 2'000'000'000;
// CShopDlg::GetDiscountPrice 0xC57880 refuses a discount below 70% of
// Item.wz price, compared as 70 * price < 100 * Item.wz price
constexpr int64_t kDiscountFloorPercent = 70;
// GetDiscountPriceByGuildSkill rounds up when the first decimal is 5 or more
constexpr int64_t kRoundTenths = 10;
constexpr int64_t kRoundUpTenth = 5;
// CShopDlg::SendBuyRequest 0xC5FC70 asks a count only for a quantity of 1
constexpr uint16_t kSingleQuantity = 1;

std::string Path(const std::filesystem::path& path) {
  return path.generic_string();
}

using FileLoader = util::TomlReader<ShopLoadError>;

constexpr std::array<std::string_view, 7> kShopKeys = {
    "npc", "speaker", "select_npc_item_id", "coins", "items",
    "tab", "recharge"};
constexpr std::array<std::string_view, 2> kTabKeys = {"name", "items"};
constexpr std::array<std::string_view, 2> kCoinKeys = {"item", "name"};
constexpr std::array<std::string_view, 3> kRechargeKeys = {"item", "unit_price",
                                                           "max_per_slot"};
constexpr std::array<std::string_view, 2> kFriendshipKeys = {"mob", "points"};
// recharge.toml in the shop folder holds the rows every shop recharges
constexpr std::string_view kGlobalRechargeFile = "recharge";
constexpr std::array<std::string_view, 1> kGlobalRechargeKeys = {"recharge"};
constexpr std::array<std::string_view, 25> kItemKeys = {
    "item",           "price",           "discount_rate", "token_item",
    "token_price",    "point_quest",     "point_price",   "quest_ex_id",
    "quest_ex_key",   "quest_ex_value",  "item_period",   "level_limited",
    "show_level_min", "show_level_max",  "quest",         "sell_start",
    "sell_end",       "potential_grade", "buy_limit",     "buy_limit_reset",
    "unit_price",     "quantity",        "max_per_slot",  "coin_tier",
    "friendship"};

constexpr int64_t kInt32Max = std::numeric_limits<int32_t>::max();
constexpr int64_t kInt32Min = std::numeric_limits<int32_t>::min();
constexpr int64_t kUint16Max = std::numeric_limits<uint16_t>::max();
constexpr int64_t kUint8Max = std::numeric_limits<uint8_t>::max();

const wz::ItemTemplate* RequireItem(FileLoader& loader, const toml::table& row,
                                    const std::string_view key,
                                    const int32_t item_id) {
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr) {
    loader.Error(*row.get(key), key,
                 std::format("item {} is not in Item.wz", item_id));
  }
  return item;
}

void LoadBuyLimitReset(FileLoader& loader, const toml::table& row,
                       ShopItem& item) {
  const toml::node* node = row.get("buy_limit_reset");
  if (node == nullptr) {
    return;
  }
  if (item.buy_limit == 0) {
    loader.Error(*node, "buy_limit_reset", "needs a buy_limit");
    return;
  }
  if (const auto* array = node->as_array()) {
    for (const toml::node& date : *array) {
      if (const std::optional<int64_t> millis =
              loader.Time(date, "buy_limit_reset")) {
        item.buy_limit_reset_dates.push_back(*millis);
      }
    }
    std::ranges::sort(item.buy_limit_reset_dates);
    item.buy_limit_reset = BuyLimitReset::kDates;
    if (item.buy_limit_reset_dates.empty()) {
      loader.Error(*node, "buy_limit_reset", "the date list is empty");
    }
    return;
  }
  const std::optional<std::string_view> value = node->value<std::string_view>();
  if (value == "never") {
    item.buy_limit_reset = BuyLimitReset::kNever;
  } else if (value == "daily") {
    item.buy_limit_reset = BuyLimitReset::kDaily;
  } else if (value == "weekly") {
    item.buy_limit_reset = BuyLimitReset::kWeekly;
  } else {
    loader.Error(*node, "buy_limit_reset",
                 "must be \"never\", \"daily\", \"weekly\" or a list of "
                 "dates");
  }
}

void LoadFriendship(FileLoader& loader, const toml::table& row,
                    ShopItem& item) {
  const toml::node* node = row.get("friendship");
  if (node == nullptr) {
    return;
  }
  const toml::table* table = node->as_table();
  if (table == nullptr) {
    loader.Error(*node, "friendship", "must be { mob = <id>, points = <n> }");
    return;
  }
  loader.CheckKeys(*table, kFriendshipKeys, "friendship");
  const auto mob = loader.Int<int32_t>(*table, "mob", 1, kInt32Max);
  const auto points = loader.Int<int32_t>(*table, "points", 1, kInt32Max);
  if (!mob || !points) {
    loader.Error(*node, "friendship", "needs a mob and points above 0");
    return;
  }
  if (wz::MobInfo::Get().GetMobTemplate(*mob) == nullptr) {
    loader.Error(*node, "friendship.mob",
                 std::format("mob {} is not in Mob.wz", *mob));
  }
  item.friendship_mob_id = *mob;
  item.friendship_points = *points;
}

void LoadTokenAndPoints(FileLoader& loader, const toml::table& row,
                        ShopItem& item) {
  item.token_item_id =
      loader.Int<int32_t>(row, "token_item", 1, kInt32Max).value_or(0);
  item.token_price =
      loader.Int<int32_t>(row, "token_price", 1, kInt32Max).value_or(0);
  if (item.token_item_id != 0) {
    std::ignore = RequireItem(loader, row, "token_item", item.token_item_id);
  }
  if ((item.token_item_id != 0) != (item.token_price != 0)) {
    loader.Error(row.source(), "token_price",
                 "token_item and token_price go together");
  }
  item.point_quest_id =
      loader.Int<int32_t>(row, "point_quest", 1, kUint16Max).value_or(0);
  item.point_price =
      loader.Int<int32_t>(row, "point_price", 1, kInt32Max).value_or(0);
  if ((item.point_quest_id != 0) != (item.point_price != 0)) {
    loader.Error(row.source(), "point_price",
                 "point_quest and point_price go together");
  }
  if (item.point_price != 0 && item.token_price != 0) {
    loader.Error(row.source(), "point_price",
                 "a token price and a point price together cannot be bought");
  }
}

void LoadQuestFields(FileLoader& loader, const toml::table& row,
                     ShopItem& item) {
  item.quest_ex_id =
      loader.Int<int32_t>(row, "quest_ex_id", 0, kUint16Max).value_or(0);
  item.quest_ex_key = loader.String(row, "quest_ex_key").value_or("");
  item.quest_ex_value =
      loader.Int<int32_t>(row, "quest_ex_value", kInt32Min, kInt32Max)
          .value_or(0);
  if ((item.quest_ex_id != 0) != !item.quest_ex_key.empty()) {
    loader.Error(row.source(), "quest_ex_key",
                 "quest_ex_id and quest_ex_key go together");
  }
  item.quest_id = loader.Int<int32_t>(row, "quest", 0, kUint16Max).value_or(0);
  if (item.quest_id != 0 &&
      wz::QuestInfo::Get().GetQuest(item.quest_id) == nullptr) {
    loader.Error(*row.get("quest"), "quest",
                 std::format("quest {} is not in Quest.wz", item.quest_id));
  }
}

void LoadLevelAndTime(FileLoader& loader, const toml::table& row,
                      ShopItem& item) {
  item.level_limited =
      loader
          .Int<int32_t>(row, "level_limited", -character::kMaxLevel,
                        character::kMaxLevel)
          .value_or(0);
  item.show_level_min =
      loader.Int<uint16_t>(row, "show_level_min", 0, character::kMaxLevel)
          .value_or(0);
  item.show_level_max =
      loader.Int<uint16_t>(row, "show_level_max", 0, character::kMaxLevel)
          .value_or(0);
  if (item.show_level_max != 0 && item.show_level_max < item.show_level_min) {
    loader.Error(row.source(), "show_level_max", "is below show_level_min");
  }
  item.sell_start = loader.Time(row, "sell_start").value_or(0);
  item.sell_end = loader.Time(row, "sell_end").value_or(0);
  if (item.sell_end != 0 && item.sell_end <= item.sell_start) {
    loader.Error(row.source(), "sell_end", "is not after sell_start");
  }
  item.item_period =
      loader.Int<int32_t>(row, "item_period", 0, kInt32Max).value_or(0);
}

void LoadPotentialGrade(FileLoader& loader, const toml::table& row,
                        const wz::ItemTemplate& source, ShopItem& item) {
  item.potential_grade =
      loader
          .Int<int32_t>(row, "potential_grade", 0,
                        std::to_underlying(item::PotentialGrade::kLegendary))
          .value_or(0);
  if (item.potential_grade == 0) {
    return;
  }
  if (item::GetItemSlotType(item.item_id) != item::ItemSlotType::kEquip ||
      source.cash() != 0 || source.no_potential() != 0 ||
      item::IsNoPotentialBodyPart(item.item_id)) {
    loader.Error(*row.get("potential_grade"), "potential_grade",
                 "only an equip that can hold a potential has a grade");
  }
  if (item.quantity != kSingleQuantity) {
    loader.Error(*row.get("potential_grade"), "potential_grade",
                 "a row with a potential grade sells one equip");
  }
}

void LoadStack(FileLoader& loader, const toml::table& row,
               const wz::ItemTemplate& source, ShopItem& item) {
  const bool rechargeable = item::IsRechargeableItem(item.item_id);
  if (rechargeable) {
    if (row.contains("quantity")) {
      loader.Error(*row.get("quantity"), "quantity",
                   "a rechargeable item has no quantity on the wire");
    }
    item.unit_price =
        loader.Double(row, "unit_price").value_or(source.unit_price());
  } else {
    if (row.contains("unit_price")) {
      loader.Error(*row.get("unit_price"), "unit_price",
                   "only rechargeable items (207, 233) have a unit price");
    }
    item.quantity =
        loader.Int<uint16_t>(row, "quantity", 1, item::kMaxBundleNumber)
            .value_or(1);
  }
  const int32_t slot_max = item::GetSlotMax(source);
  item.max_per_slot = loader.Int<uint16_t>(row, "max_per_slot", 1, kUint16Max)
                          .value_or(static_cast<uint16_t>(std::min<int32_t>(
                              slot_max, std::numeric_limits<uint16_t>::max())));
  if (int64_t{item.quantity} * item.max_per_slot > item::kMaxBundleNumber &&
      item.quantity > 1) {
    loader.Error(row.source(), "quantity",
                 "quantity times max_per_slot passes a stack");
  }
}

std::optional<ShopItem> LoadItem(FileLoader& loader, const toml::node& node,
                                 const ShopTab tab, const bool coin_shop) {
  const toml::table* row = node.as_table();
  if (row == nullptr) {
    loader.Error(node, "items", "each item must be an inline table");
    return std::nullopt;
  }
  const size_t errors = loader.error_count();
  loader.CheckKeys(*row, kItemKeys, "an item");
  ShopItem item;
  item.line = static_cast<int32_t>(node.source().begin.line);
  item.tab = tab;
  const std::optional<int32_t> item_id =
      loader.Int<int32_t>(*row, "item", 1, kInt32Max);
  if (!item_id) {
    loader.Error(node, "item", "every item needs an item id");
    return std::nullopt;
  }
  item.item_id = *item_id;
  const wz::ItemTemplate* source = RequireItem(loader, *row, "item", *item_id);
  if (source == nullptr) {
    return std::nullopt;
  }
  if (item::IsPetItem(item.item_id)) {
    loader.Error(*row->get("item"), "item", "pets are not sold in shops");
  }
  item.price = loader.Int<int32_t>(*row, "price", 0, kInt32Max).value_or(0);
  item.discount_rate =
      loader.Int<uint8_t>(*row, "discount_rate", 0, util::kPercent - 1)
          .value_or(0);
  LoadTokenAndPoints(loader, *row, item);
  if (item.price != 0 && (item.token_price != 0 || item.point_price != 0)) {
    loader.Error(*row, item.token_price != 0 ? "token_price" : "point_price",
                 "a meso price and a token or point price together cannot "
                 "be bought (CShopDlg::OnButtonClicked refuses it)");
  }
  if (item.recharge_only()) {
    loader.Error(*row, "price",
                 "needs a price, a token price or a point price "
                 "(recharge-only rows go in recharge = [...])");
  }
  LoadQuestFields(loader, *row, item);
  LoadLevelAndTime(loader, *row, item);
  item.buy_limit =
      loader.Int<int32_t>(*row, "buy_limit", 0, kUint16Max).value_or(0);
  LoadBuyLimitReset(loader, *row, item);
  LoadStack(loader, *row, *source, item);
  LoadPotentialGrade(loader, *row, *source, item);
  if (const toml::node* tier = row->get("coin_tier")) {
    if (!coin_shop) {
      loader.Error(*tier, "coin_tier", "only a coin shop has coin tiers");
    }
    item.coin_tier = loader.Int<uint8_t>(*row, "coin_tier", 0, kUint8Max);
  }
  LoadFriendship(loader, *row, item);
  if (loader.error_count() != errors) {
    return std::nullopt;
  }
  return item;
}

std::optional<ShopItem> LoadRecharge(FileLoader& loader,
                                     const toml::node& node) {
  const toml::table* row = node.as_table();
  if (row == nullptr) {
    loader.Error(node, "recharge", "each entry must be an inline table");
    return std::nullopt;
  }
  const size_t errors = loader.error_count();
  loader.CheckKeys(*row, kRechargeKeys, "a recharge entry");
  ShopItem item;
  item.line = static_cast<int32_t>(node.source().begin.line);
  const std::optional<int32_t> item_id =
      loader.Int<int32_t>(*row, "item", 1, kInt32Max);
  if (!item_id) {
    loader.Error(node, "item", "every recharge entry needs an item id");
    return std::nullopt;
  }
  item.item_id = *item_id;
  const wz::ItemTemplate* source = RequireItem(loader, *row, "item", *item_id);
  if (source == nullptr) {
    return std::nullopt;
  }
  if (!item::IsRechargeableItem(item.item_id)) {
    loader.Error(*row->get("item"), "item",
                 "only throwing stars (207) and bullets (233) recharge");
  }
  LoadStack(loader, *row, *source, item);
  if (item.unit_price <= 0) {
    loader.Error(*row, "unit_price",
                 "needs a unit price above 0 (CShopDlg offers recharge only "
                 "then)");
  }
  if (loader.error_count() != errors) {
    return std::nullopt;
  }
  return item;
}

void LoadRechargeRows(FileLoader& loader, const toml::table& root,
                      std::vector<ShopItem>& rows) {
  const toml::node* recharge = root.get("recharge");
  if (recharge == nullptr) {
    return;
  }
  const toml::array* array = recharge->as_array();
  if (array == nullptr) {
    loader.Error(*recharge, "recharge", "must be a list of recharge rows");
    return;
  }
  for (const toml::node& entry : *array) {
    std::optional<ShopItem> item = LoadRecharge(loader, entry);
    if (!item) {
      continue;
    }
    if (std::ranges::any_of(rows, [&](const ShopItem& row) {
          return row.item_id == item->item_id && row.recharge_only();
        })) {
      loader.Error(entry, "item",
                   std::format("item {} is in recharge twice", item->item_id));
      continue;
    }
    rows.push_back(std::move(*item));
  }
}

// Every shop with a sell side gets these rows for the items it does not list
void AddGlobalRecharge(std::span<const ShopItem> global, NpcShop& shop,
                       std::vector<ShopLoadError>& errors) {
  if (shop.coin_shop) {
    return;
  }
  for (const ShopItem& row : global) {
    if (!std::ranges::contains(shop.items, row.item_id, &ShopItem::item_id)) {
      shop.items.push_back(row);
    }
  }
  if (shop.items.size() > kMaxShopItems) {
    errors.push_back(
        {.path = shop.path,
         .line = 0,
         .key = "recharge",
         .message = std::format("{} items with the global recharge rows pass "
                                "the u16 count",
                                shop.items.size())});
  }
}

std::optional<ShopTab> LoadTabName(FileLoader& loader, const toml::table& tab) {
  const toml::node* node = tab.get("name");
  if (node == nullptr) {
    loader.Error(tab.source(), "name", "every [[tab]] needs a name");
    return std::nullopt;
  }
  const std::optional<std::string_view> name = node->value<std::string_view>();
  const std::optional<ShopTab> found =
      name ? ShopTabFromName(*name) : std::nullopt;
  if (!found) {
    std::string valid;
    for (const ShopTabName& entry : kShopTabNames) {
      valid += valid.empty() ? "" : ", ";
      valid += entry.name;
    }
    loader.Error(*node, "name",
                 std::format("unknown tab name (valid: {})", valid));
  }
  return found;
}

void LoadItems(FileLoader& loader, const toml::node* node, const ShopTab tab,
               NpcShop& shop) {
  if (node == nullptr) {
    return;
  }
  const toml::array* items = node->as_array();
  if (items == nullptr) {
    loader.Error(*node, "items", "must be a list of items");
    return;
  }
  for (const toml::node& entry : *items) {
    if (std::optional<ShopItem> item =
            LoadItem(loader, entry, tab, shop.coin_shop)) {
      shop.items.push_back(std::move(*item));
    }
  }
}

void LoadNpcs(FileLoader& loader, const toml::table& root, NpcShop& shop) {
  const toml::node* node = root.get("npc");
  if (node == nullptr) {
    return;
  }
  std::vector<const toml::node*> entries;
  if (const toml::array* array = node->as_array()) {
    for (const toml::node& entry : *array) {
      entries.push_back(&entry);
    }
  } else {
    entries.push_back(node);
  }
  for (const toml::node* entry : entries) {
    const std::optional<int64_t> id = entry->value_exact<int64_t>();
    if (!id || *id <= 0 || *id > kInt32Max) {
      loader.Error(*entry, "npc", "must be an NPC id or a list of them");
      continue;
    }
    const auto npc_id = static_cast<int32_t>(*id);
    if (wz::NpcInfo::Get().GetNpcTemplate(npc_id) == nullptr) {
      loader.Error(*entry, "npc",
                   std::format("npc {} is not in Npc.wz", npc_id));
      continue;
    }
    if (std::ranges::contains(shop.npcs, npc_id)) {
      loader.Error(*entry, "npc",
                   std::format("npc {} is listed twice", npc_id));
      continue;
    }
    shop.npcs.push_back(npc_id);
  }
}

void LoadCoins(FileLoader& loader, const toml::table& root, NpcShop& shop) {
  const toml::node* node = root.get("coins");
  if (node == nullptr) {
    return;
  }
  shop.coin_shop = true;
  const toml::array* coins = node->as_array();
  if (coins == nullptr) {
    loader.Error(*node, "coins", "must be a list of { item, name }");
    return;
  }
  for (const toml::node& entry : *coins) {
    const toml::table* coin = entry.as_table();
    if (coin == nullptr) {
      loader.Error(entry, "coins", "each coin must be an inline table");
      continue;
    }
    loader.CheckKeys(*coin, kCoinKeys, "a coin");
    const std::optional<int32_t> item_id =
        loader.Int<int32_t>(*coin, "item", 1, kInt32Max);
    if (!item_id) {
      loader.Error(entry, "item", "every coin needs an item id");
      continue;
    }
    std::ignore = RequireItem(loader, *coin, "item", *item_id);
    shop.coins.push_back({.item_id = *item_id,
                          .name = loader.String(*coin, "name").value_or("")});
  }
}

std::optional<NpcShop> LoadShopFile(FileLoader& loader, const int32_t shop_id,
                                    const toml::table& root) {
  const size_t errors = loader.error_count();
  loader.CheckKeys(root, kShopKeys, "a shop");
  NpcShop shop;
  shop.shop_id = shop_id;
  shop.path = loader.path();
  LoadNpcs(loader, root, shop);
  if (const auto speaker = loader.Int<int32_t>(root, "speaker", 1, kInt32Max)) {
    if (wz::NpcInfo::Get().GetNpcTemplate(*speaker) == nullptr) {
      loader.Error(*root.get("speaker"), "speaker", "must exist in Npc.wz");
    }
    shop.speaker = *speaker;
  }
  shop.select_npc_item_id =
      loader.Int<uint32_t>(root, "select_npc_item_id", 0, kInt32Max)
          .value_or(0);
  LoadCoins(loader, root, shop);
  LoadItems(loader, root.get("items"), kDefaultShopTab, shop);
  if (const toml::node* tabs = root.get("tab")) {
    if (root.contains("items")) {
      loader.Error(*tabs, "tab", "use either items = [...] or [[tab]]");
    }
    const toml::array* array = tabs->as_array();
    if (array == nullptr) {
      loader.Error(*tabs, "tab", "must be written as [[tab]] sections");
    } else {
      std::vector<ShopTab> seen;
      for (const toml::node& entry : *array) {
        const toml::table* tab = entry.as_table();
        if (tab == nullptr) {
          loader.Error(entry, "tab", "must be a [[tab]] section");
          continue;
        }
        loader.CheckKeys(*tab, kTabKeys, "a [[tab]]");
        const std::optional<ShopTab> id = LoadTabName(loader, *tab);
        if (!id) {
          continue;
        }
        if (std::ranges::contains(seen, *id)) {
          loader.Error(
              *tab->get("name"), "name",
              std::format("tab {} is declared twice", ShopTabFileName(*id)));
        }
        seen.push_back(*id);
        LoadItems(loader, tab->get("items"), *id, shop);
      }
    }
  }
  shop.buy_item_count = shop.items.size();
  LoadRechargeRows(loader, root, shop.items);
  for (size_t i = 0; i < shop.buy_item_count; ++i) {
    shop.items[i].index = static_cast<int32_t>(i);
  }
  if (shop.items.empty()) {
    loader.Error(root.source(), "items", "the shop sells nothing");
  }
  if (shop.items.size() > kMaxShopItems) {
    loader.Error(root.source(), "items",
                 std::format("{} items pass the u16 count", shop.items.size()));
  }
  if (loader.error_count() != errors) {
    return std::nullopt;
  }
  return shop;
}

int64_t LastPeriodStart(const int64_t now, const int64_t period,
                        const int64_t offset) {
  const int64_t since = now - offset;
  const int64_t periods =
      since >= 0 ? since / period : (since - period + 1) / period;
  return periods * period + offset;
}

std::unexpected<ShopRefusal> Refuse(
    const ShopResultCode code, const std::string_view reason,
    const std::optional<int32_t> value = std::nullopt) {
  return std::unexpected(
      ShopRefusal{.code = code, .value = value, .reason = reason});
}

int32_t CharacterLevel(const character::CharacterData& character) {
  return character.character_stat().level;
}

int32_t QuestExNumber(const character::CharacterData& character,
                      const ShopItem& item) {
  const std::string_view text = character.GetQuestEx(
      static_cast<uint16_t>(item.quest_ex_id), item.quest_ex_key);
  int32_t value = 0;
  std::from_chars(text.data(), text.data() + text.size(), value);
  return value;
}

// RedLeafFriendshipInfo entries: 4 x (u32 mob id, u32 points)
constexpr size_t kFriendshipEntrySize = 8;

int32_t FriendshipPoints(const character::CharacterData& character,
                         const int32_t mob_id) {
  const character::RedLeafFriendshipInfo& info =
      character.ex().red_leaf_friendship;
  const std::span<const uint8_t> bytes = info.entries.view();
  for (size_t offset = 0; offset + kFriendshipEntrySize <= bytes.size();
       offset += kFriendshipEntrySize) {
    int32_t mob = 0;
    int32_t points = 0;
    std::memcpy(&mob, bytes.data() + offset, sizeof(mob));
    std::memcpy(&points, bytes.data() + offset + sizeof(mob), sizeof(points));
    if (mob == mob_id) {
      return points;
    }
  }
  return 0;
}

// CShopDlg 0xC55120: the character holds coin[i] for some i <= tier
bool HoldsCoinForTier(const character::CharacterData& character,
                      const NpcShop& shop, const uint8_t tier) {
  for (size_t i = 0; i < shop.coins.size() && i <= tier; ++i) {
    if (inventory::GetItemCount(character, shop.coins[i].item_id) > 0) {
      return true;
    }
  }
  return false;
}

std::expected<void, ShopRefusal> CheckBuyGates(
    const character::CharacterData& character, const NpcShop& shop,
    const ShopItem& item, const int64_t now) {
  const int32_t level = CharacterLevel(character);
  if ((item.show_level_min != 0 && std::cmp_less(level, item.show_level_min)) ||
      (item.show_level_max != 0 &&
       std::cmp_greater(level, item.show_level_max))) {
    return Refuse(ShopResultCode::kBuyNoQuestEx, "outside the show levels");
  }
  if (item.quest_id != 0 &&
      quest::GetQuestState(character, static_cast<uint16_t>(item.quest_id)) !=
          quest::QuestState::kPerform) {
    return Refuse(ShopResultCode::kBuyNoQuestEx, "quest not in progress");
  }
  if (item.level_limited > 0 && level < item.level_limited) {
    return Refuse(ShopResultCode::kLimitLevelLess, "level too low",
                  item.level_limited);
  }
  if (item.level_limited < 0 && level >= -item.level_limited) {
    return Refuse(ShopResultCode::kLimitLevelMore, "level too high",
                  item.level_limited);
  }
  if ((item.sell_start != 0 && now < item.sell_start) ||
      (item.sell_end != 0 && now >= item.sell_end)) {
    return Refuse(ShopResultCode::kBuyInvalidTime, "outside the sell time");
  }
  if (item.quest_ex_id != 0 &&
      QuestExNumber(character, item) < item.quest_ex_value) {
    return Refuse(ShopResultCode::kBuyNoQuestEx, "QuestEx too low");
  }
  if (item.friendship_points != 0 &&
      FriendshipPoints(character, item.friendship_mob_id) <
          item.friendship_points) {
    return Refuse(ShopResultCode::kBuyNoPoint, "friendship points too low");
  }
  if (shop.coin_shop && item.coin_tier &&
      !HoldsCoinForTier(character, shop, *item.coin_tier)) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "coin tier");
  }
  return {};
}

// CShopDlg::SendBuyRequest 0xC5FC70 asks a count only in this case
bool AsksCount(const ShopItem& item) {
  return item::IsBundleItem(item.item_id) && item.quantity == kSingleQuantity &&
         item.max_per_slot > 1 && item.buy_limit == 0;
}

std::optional<ShopResultCode> FromInventoryError(
    const inventory::InventoryError error) {
  switch (error) {
    case inventory::InventoryError::kInventoryFull:
    case inventory::InventoryError::kOnlyItem:
      return ShopResultCode::kBuyUnknown;
    case inventory::InventoryError::kNotEnoughItems:
      return ShopResultCode::kBuyNoToken;
    default:
      return std::nullopt;
  }
}

}  // namespace

std::optional<ShopTab> ShopTabFromName(const std::string_view name) {
  const auto* const found =
      std::ranges::find(kShopTabNames, name, &ShopTabName::name);
  return found != kShopTabNames.end() ? std::optional(found->tab)
                                      : std::nullopt;
}

std::string_view ShopTabFileName(const ShopTab tab) {
  const auto* const found =
      std::ranges::find(kShopTabNames, tab, &ShopTabName::tab);
  return found != kShopTabNames.end() ? found->name : "unknown";
}

const ShopItem* NpcShop::FindRecharge(const int32_t item_id) const {
  for (const ShopItem& item : items) {
    if (item.item_id == item_id && item::IsRechargeableItem(item_id) &&
        item.unit_price > 0) {
      return &item;
    }
  }
  return nullptr;
}

ShopInfo::ShopInfo(std::vector<NpcShop> shops,
                   std::vector<std::pair<int32_t, int32_t>> npc_index)
    : shops_(std::move(shops)), npc_index_(std::move(npc_index)) {
  std::ranges::sort(shops_, {}, &NpcShop::shop_id);
  std::ranges::sort(npc_index_);
  for (const NpcShop& shop : shops_) {
    for (const ShopItem& item : shop.buy_items()) {
      sold_item_ids_.push_back(item.item_id);
    }
  }
  std::ranges::sort(sold_item_ids_);
  const auto [first, last] = std::ranges::unique(sold_item_ids_);
  sold_item_ids_.erase(first, last);
  sold_item_ids_.shrink_to_fit();
}

bool ShopInfo::SellsItem(const int32_t item_id) const {
  return std::ranges::binary_search(sold_item_ids_, item_id);
}

const NpcShop* ShopInfo::GetShop(const int32_t shop_id) const {
  return util::FindSorted(shops_, shop_id, &NpcShop::shop_id);
}

const NpcShop* ShopInfo::GetShopByNpc(const int32_t npc_template_id) const {
  const auto* const found = util::FindSorted(
      npc_index_, npc_template_id, &std::pair<int32_t, int32_t>::first);
  return found != nullptr ? GetShop(found->second) : nullptr;
}

std::filesystem::path ShopRootFromEnvironment() {
  return util::DataPathFromEnvironment("LONEMS_SHOP_DIR", "shop");
}

ShopLoadResult LoadShopInfo(const std::filesystem::path& root) {
  ShopLoadResult result;
  std::vector<NpcShop> shops;
  std::error_code error;
  if (!std::filesystem::is_directory(root, error)) {
    result.errors.push_back({.path = Path(root),
                             .line = 0,
                             .key = "",
                             .message = "the shop folder does not exist"});
    return result;
  }
  std::vector<ShopItem> global_recharge;
  for (const std::filesystem::path& file : util::TomlFilesIn(root)) {
    FileLoader loader(Path(file), result.errors, result.warnings);
    const std::string stem = file.stem().string();
    if (stem == kGlobalRechargeFile) {
      toml::parse_result parsed_file = toml::parse_file(Path(file));
      if (!parsed_file) {
        const toml::parse_error& parse_error = parsed_file.error();
        loader.Error(parse_error.source(), "", parse_error.description());
        continue;
      }
      loader.CheckKeys(parsed_file.table(), kGlobalRechargeKeys,
                       "the global recharge file");
      LoadRechargeRows(loader, parsed_file.table(), global_recharge);
      continue;
    }
    const int32_t shop_id = util::ParseInt32(stem).value_or(0);
    if (shop_id <= 0) {
      result.errors.push_back(
          {.path = loader.path(),
           .line = 0,
           .key = "",
           .message = "the file name must be the shop id, like 1011100.toml"});
      continue;
    }
    toml::parse_result parsed_file = toml::parse_file(Path(file));
    if (!parsed_file) {
      const toml::parse_error& parse_error = parsed_file.error();
      loader.Error(parse_error.source(), "", parse_error.description());
      continue;
    }
    if (std::optional<NpcShop> shop =
            LoadShopFile(loader, shop_id, parsed_file.table())) {
      shops.push_back(std::move(*shop));
    }
  }
  for (NpcShop& shop : shops) {
    AddGlobalRecharge(global_recharge, shop, result.errors);
  }
  std::vector<std::pair<int32_t, int32_t>> npc_index;
  for (const NpcShop& shop : shops) {
    for (const int32_t npc : shop.npcs) {
      npc_index.emplace_back(npc, shop.shop_id);
    }
  }
  std::ranges::sort(npc_index);
  for (size_t i = 1; i < npc_index.size(); ++i) {
    if (npc_index[i].first == npc_index[i - 1].first) {
      const NpcShop* other = nullptr;
      for (const NpcShop& shop : shops) {
        if (shop.shop_id == npc_index[i].second) {
          other = &shop;
        }
      }
      result.errors.push_back(
          {.path = other != nullptr ? other->path : Path(root),
           .line = 0,
           .key = "npc",
           .message =
               std::format("npc {} is in shops {} and {}", npc_index[i].first,
                           npc_index[i - 1].second, npc_index[i].second)});
    }
  }
  if (result.errors.empty()) {
    result.info = std::make_shared<const ShopInfo>(std::move(shops),
                                                   std::move(npc_index));
  }
  return result;
}

void LogShopCoverage(const ShopInfo& shops) {
  size_t missing = 0;
  std::string sample;
  for (const wz::NpcTemplate& npc : wz::NpcInfo::Get().npcs()) {
    if (npc.shop() == 0 || shops.GetShopByNpc(npc.template_id()) != nullptr) {
      continue;
    }
    if (missing < 20) {
      sample += sample.empty() ? "" : ", ";
      sample += std::to_string(npc.template_id());
    }
    ++missing;
  }
  if (missing == 0) {
    util::LogInfo("Shops: every Npc.wz info/shop NPC has a shop file");
    return;
  }
  util::LogInfo("Shops: {} Npc.wz info/shop NPCs have no shop file ({}{})",
                missing, sample, missing > 20 ? ", ..." : "");
}

character::RedLeafFriendshipInfo MakeFriendshipPrice(const ShopItem& item) {
  character::RedLeafFriendshipInfo info;
  if (item.friendship_points == 0) {
    return info;
  }
  info.count = 1;
  std::array<uint8_t, character::kRedLeafFriendshipEntriesLength> bytes{};
  std::memcpy(bytes.data(), &item.friendship_mob_id,
              sizeof(item.friendship_mob_id));
  std::memcpy(bytes.data() + sizeof(item.friendship_mob_id),
              &item.friendship_points, sizeof(item.friendship_points));
  info.entries.assign(bytes);
  return info;
}

namespace {

// CShopDlg::GetDiscountPriceByGuildSkill 0xC56E40
int64_t GetDiscountPriceByGuildSkill(const int64_t price,
                                     const int32_t discount_r) {
  if (discount_r <= 0 || price <= 0) {
    return price;
  }
  const double discounted =
      static_cast<double>((util::kPercent - discount_r) * price) /
      static_cast<double>(util::kPercent);
  auto result = static_cast<int64_t>(discounted);
  if (static_cast<int64_t>(discounted * kRoundTenths) % kRoundTenths >=
      kRoundUpTenth) {
    ++result;
  }
  return std::min(price, result);
}

int64_t GetItemDiscountPrice(const ShopItem& item) {
  if (item.discount_rate == 0 || item.price <= 0) {
    return item.price;
  }
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item.item_id);
  const int64_t base = source != nullptr ? source->price() : 0;
  if (kDiscountFloorPercent * item.price < util::kPercent * base) {
    return item.price;
  }
  const int64_t discounted =
      ((util::kPercent - item.discount_rate) * int64_t{item.price} +
       util::kPercent / 2) /
      util::kPercent;
  return discounted > 0 && discounted < item.price ? discounted : item.price;
}

}  // namespace

int64_t GetBuyUnitPrice(const ShopItem& item, const int32_t guild_discount_r) {
  return std::min(GetItemDiscountPrice(item),
                  GetDiscountPriceByGuildSkill(item.price, guild_discount_r));
}

int32_t GetPointBalance(const character::CharacterData& character,
                        const uint16_t point_quest) {
  const std::string_view text =
      character.GetQuestEx(point_quest, kPointQuestExKey);
  int32_t value = 0;
  std::from_chars(text.data(), text.data() + text.size(), value);
  return std::max(value, 0);
}

int64_t GetBuyUnitPoints(const ShopItem& item, const int32_t point_discount_r) {
  if (std::cmp_not_equal(item.point_quest_id,
                         constants::kPartyQuestPointQuest)) {
    return item.point_price;
  }
  const int64_t points =
      GetDiscountPriceByGuildSkill(item.point_price, point_discount_r);
  return points > 0 ? points : item.point_price;
}

int64_t GetSellPrice(const int32_t item_id, const int32_t count) {
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item_id);
  if (source == nullptr) {
    return 0;
  }
  if (item::IsRechargeableItem(item_id)) {
    return int64_t{source->price()} +
           static_cast<int64_t>(std::ceil(count * source->unit_price()));
  }
  return int64_t{source->price()} * count;
}

bool IsBuyLimitExpired(const ShopItem& item, const int64_t bought_at,
                       const int64_t now) {
  switch (item.buy_limit_reset) {
    case BuyLimitReset::kNever:
      return false;
    case BuyLimitReset::kDaily:
      return bought_at < LastPeriodStart(now, constants::kShopDayMillis, 0);
    case BuyLimitReset::kWeekly:
      return bought_at < LastPeriodStart(now, constants::kShopWeekMillis,
                                         constants::kShopWeekStartOffsetMillis);
    case BuyLimitReset::kDates:
      return std::ranges::any_of(
          item.buy_limit_reset_dates,
          [&](const int64_t date) { return bought_at < date && date <= now; });
  }
  return false;
}

const character::BuyLimitData* FindBuyLimit(
    const character::CharacterRecords& records, const int32_t npc_template_id,
    const ShopItem& item, const int64_t now) {
  for (const character::BuyLimitData& limit : records.npc_shop_buy_limits) {
    if (std::cmp_equal(limit.npc_id, npc_template_id) &&
        std::cmp_equal(limit.item_index, item.index)) {
      return limit.item_id == item.item_id &&
                     !IsBuyLimitExpired(item, limit.bought_at, now)
                 ? &limit
                 : nullptr;
    }
  }
  return nullptr;
}

namespace {

int64_t BoughtItemExpiry(const ShopItem& item, const int64_t now) {
  return item.item_period > 0
             ? now + int64_t{item.item_period} * util::kMillisPerMinute
             : 0;
}

}  // namespace

std::expected<ShopBuyPlan, ShopRefusal> PlanShopBuy(
    const character::CharacterData& character, const NpcShop& shop,
    const int32_t npc_template_id, const ShopBuyRequest& request,
    const int32_t guild_discount_r, const int32_t point_discount_r,
    const size_t sns_available, const int64_t now) {
  if (request.index >= shop.buy_item_count) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "index out of range");
  }
  const ShopItem& item = shop.items[request.index];
  if (item.item_id != request.item_id) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "item id mismatch");
  }
  const uint16_t max_count = AsksCount(item) ? item.max_per_slot : 1;
  if (request.count < 1 || request.count > max_count) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "count out of range");
  }
  if (std::cmp_not_equal(request.unit_price,
                         GetBuyUnitPrice(item, guild_discount_r))) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "unit price mismatch");
  }
  if (const auto gates = CheckBuyGates(character, shop, item, now); !gates) {
    return std::unexpected(gates.error());
  }
  ShopBuyPlan plan;
  plan.item = &item;
  if (item.buy_limit > 0) {
    const character::BuyLimitData* record =
        FindBuyLimit(character.records(), npc_template_id, item, now);
    const int32_t bought = record != nullptr ? record->count : 0;
    const int32_t remaining = item.buy_limit - bought;
    if (remaining <= 0) {
      return Refuse(ShopResultCode::kNoLongerPurchasable, "buy limit reached");
    }
    if (std::cmp_greater(request.count, remaining)) {
      return Refuse(ShopResultCode::kBuyStockOver, "over the buy limit",
                    remaining);
    }
    plan.limit_count = static_cast<uint16_t>(bought + request.count);
  }
  inventory::PlanBuilder builder(character);
  if (item.point_price > 0) {
    const int64_t points =
        GetBuyUnitPoints(item, point_discount_r) * request.count;
    const int64_t held =
        GetPointBalance(character, static_cast<uint16_t>(item.point_quest_id));
    if (held < points) {
      return Refuse(ShopResultCode::kBuyNoPoint, "not enough points");
    }
    plan.point_quest_id = static_cast<uint16_t>(item.point_quest_id);
    plan.points_left = held - points;
  }
  if (item.token_price > 0) {
    const int64_t tokens = int64_t{item.token_price} * request.count;
    if (tokens > std::numeric_limits<int32_t>::max() ||
        inventory::GetItemCount(character, item.token_item_id) < tokens) {
      return Refuse(ShopResultCode::kBuyNoToken, "not enough tokens");
    }
    builder.Remove(item.token_item_id, static_cast<int32_t>(tokens));
  } else {
    plan.money = -GetBuyUnitPrice(item, guild_discount_r) * request.count;
    if (character.character_stat().money < -plan.money) {
      return Refuse(ShopResultCode::kBuyNoMoney, "not enough mesos");
    }
  }
  plan.bought = int32_t{item.quantity} * request.count;
  if (item.potential_grade != 0) {
    const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item.item_id);
    if (source == nullptr || plan.bought != 1) {
      return Refuse(ShopResultCode::kSellIncorrectRequest,
                    "the graded equip cannot be made");
    }
    item::ItemSlot made = item::MakeItem(*source, item.item_id, 1, 0,
                                         BoughtItemExpiry(item, now));
    auto* equip = std::get_if<item::ItemSlotEquip>(&made);
    if (equip == nullptr) {
      return Refuse(ShopResultCode::kSellIncorrectRequest,
                    "the graded item is not an equip");
    }
    item::SetHiddenPotential(
        *equip, static_cast<item::PotentialGrade>(item.potential_grade), false);
    plan.placed_item = std::move(made);
  }
  builder.Add(item.item_id, plan.bought, BoughtItemExpiry(item, now));
  auto change = builder.Finish(sns_available);
  if (!change) {
    const std::optional<ShopResultCode> code =
        FromInventoryError(change.error());
    return Refuse(code.value_or(ShopResultCode::kSellIncorrectRequest),
                  "the plan failed");
  }
  plan.change = *change;
  return plan;
}

namespace {

constexpr int32_t kGoldenMapleLeafItemId = 4033247;

bool IsSellableInventoryTab(const inventory::InventoryType tab) {
  return tab >= inventory::InventoryType::kEquip &&
         tab <= inventory::InventoryType::kEtc;
}

bool CanSellSlot(const character::CharacterData& character,
                 const inventory::InventoryItem& held,
                 const wz::ItemTemplate& source) {
  const item::ItemSlotBase& base = item::Base(held.item);
  if (base.item_id == kGoldenMapleLeafItemId || source.cash() != 0 ||
      source.quest() != 0 || source.not_sale() != 0 || base.IsCashItem() ||
      item::IsProtected(held.item) ||
      std::holds_alternative<item::ItemSlotPet>(held.item)) {
    return false;
  }
  if (const auto* equip = std::get_if<item::ItemSlotEquip>(&held.item);
      equip != nullptr && equip->IsVestige()) {
    return false;
  }
  return !item::IsOpenBagWithItems(held.item, character);
}

std::optional<SellableItem> InspectSellableSlot(
    const character::CharacterData& character,
    const inventory::InventoryType tab, const int16_t position,
    const int64_t now) {
  const inventory::Inventory& inventory = character.inventory(tab);
  if (position < 1 || std::cmp_greater(position, inventory.slot_count()) ||
      inventory.held(position) != 0) {
    return std::nullopt;
  }
  const inventory::InventoryItem* held = inventory.Find(position);
  if (held == nullptr) {
    return std::nullopt;
  }
  const item::ItemSlotBase& base = item::Base(held->item);
  if (base.IsExpired(now)) {
    return std::nullopt;
  }
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(base.item_id);
  if (source == nullptr || !CanSellSlot(character, *held, *source)) {
    return std::nullopt;
  }
  int32_t count = 1;
  if (const auto* bundle = std::get_if<item::ItemSlotBundle>(&held->item)) {
    count = bundle->number;
  }
  if (count <= 0) {
    return std::nullopt;
  }
  const int64_t price = GetSellPrice(base.item_id, count);
  if (price < 0 || price > kSellLimitPriceAtOnetime) {
    return std::nullopt;
  }
  return SellableItem{.position = position,
                      .item_id = base.item_id,
                      .sn = held->sn,
                      .count = count,
                      .price = price};
}

}  // namespace

std::expected<ShopSellPlan, ShopRefusal> PlanShopSell(
    const character::CharacterData& character, const NpcShop& shop,
    const ShopSellRequest& request, const int64_t now) {
  if (shop.coin_shop) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "a coin shop");
  }
  const std::optional<inventory::InventoryType> tab =
      item::GetInventoryType(request.item_id);
  if (!tab || request.position <= 0) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "bad position");
  }
  const inventory::InventoryItem* held =
      character.inventory(*tab).Find(request.position);
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(request.item_id);
  if (held == nullptr || source == nullptr ||
      item::Base(held->item).item_id != request.item_id) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "no such item");
  }
  if (!CanSellSlot(character, *held, *source)) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "cannot be sold");
  }
  int32_t count = request.count;
  int32_t number = 1;
  if (const auto* bundle = std::get_if<item::ItemSlotBundle>(&held->item)) {
    number = bundle->number;
  }
  if (item::IsRechargeableItem(request.item_id)) {
    if (count != 1) {
      return Refuse(ShopResultCode::kSellIncorrectRequest,
                    "count out of range");
    }
    count = number;
  } else if (count < 1 || count > number) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "count out of range");
  }
  ShopSellPlan plan;
  plan.money = GetSellPrice(request.item_id, count);
  if (plan.money > kSellLimitPriceAtOnetime) {
    return Refuse(ShopResultCode::kSellLimitPriceAtOnetime, "over the cap");
  }
  if (plan.money > constants::kMaxMoney - character.character_stat().money) {
    return Refuse(ShopResultCode::kSellOverflow, "too many mesos");
  }
  auto change = inventory::PlanRemoveAt(character, *tab, request.position,
                                        request.item_id, count, now);
  if (!change) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "the plan failed");
  }
  plan.change = *change;
  return plan;
}

std::vector<SellableItem> ListSellableItems(
    const character::CharacterData& character,
    const inventory::InventoryType tab, const int64_t now) {
  std::vector<SellableItem> items;
  if (!IsSellableInventoryTab(tab)) {
    return items;
  }
  const inventory::Inventory& inventory = character.inventory(tab);
  items.reserve(inventory.size());
  for (int16_t position = 1;
       std::cmp_less_equal(position, inventory.slot_count()); ++position) {
    if (const std::optional<SellableItem> item =
            InspectSellableSlot(character, tab, position, now)) {
      items.push_back(*item);
    }
  }
  return items;
}

std::expected<ShopSellRangePlan, ShopRefusal> PlanShopSellRange(
    const character::CharacterData& character,
    const ShopSellRangeRequest& request, const int64_t now) {
  if (!IsSellableInventoryTab(request.tab)) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "bad tab");
  }
  const inventory::Inventory& inventory = character.inventory(request.tab);
  if (request.start_position < 1 ||
      request.end_position < request.start_position ||
      std::cmp_greater(request.end_position, inventory.slot_count())) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "bad position");
  }
  if (request.expected.empty() ||
      request.expected.size() > constants::kInventoryMaxSlotCount) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "nothing to sell");
  }
  const int64_t money_room = std::max<int64_t>(
      0, constants::kMaxMoney - character.character_stat().money);
  ShopSellRangePlan plan;
  size_t expected_index = 0;
  for (int16_t position = request.start_position;
       position <= request.end_position; ++position) {
    const std::optional<SellableItem> item =
        InspectSellableSlot(character, request.tab, position, now);
    if (!item) {
      continue;
    }
    if (expected_index >= request.expected.size()) {
      return Refuse(ShopResultCode::kSellIncorrectRequest, "inventory changed");
    }
    const ExpectedSellSlot& expected = request.expected[expected_index++];
    if (expected.position != item->position || expected.sn != item->sn ||
        expected.count != item->count) {
      return Refuse(ShopResultCode::kSellIncorrectRequest, "inventory changed");
    }
    if (item->price > money_room - plan.money) {
      return Refuse(ShopResultCode::kSellOverflow, "too many mesos");
    }
    if (!plan.change.Push({.type = inventory::InventoryOperationType::kRemove,
                           .tab = request.tab,
                           .position = position,
                           .item_id = item->item_id})) {
      return Refuse(ShopResultCode::kSellIncorrectRequest,
                    "too many operations");
    }
    plan.money += item->price;
    ++plan.sold_count;
  }
  if (plan.sold_count == 0 || expected_index != request.expected.size()) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "inventory changed");
  }
  return plan;
}

std::expected<ShopRechargePlan, ShopRefusal> PlanShopRecharge(
    const character::CharacterData& character, const NpcShop& shop,
    const int16_t position, const int64_t now) {
  const inventory::InventoryItem* held =
      character.inventory(inventory::InventoryType::kConsume).Find(position);
  if (held == nullptr || position <= 0) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "no such item");
  }
  const int32_t item_id = item::Base(held->item).item_id;
  const ShopItem* entry = shop.FindRecharge(item_id);
  const auto* bundle = std::get_if<item::ItemSlotBundle>(&held->item);
  if (entry == nullptr || bundle == nullptr) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "not rechargeable");
  }
  const int32_t missing = int32_t{entry->max_per_slot} - bundle->number;
  if (missing <= 0) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "already full");
  }
  ShopRechargePlan plan;
  plan.money = -static_cast<int64_t>(std::ceil(missing * entry->unit_price));
  if (character.character_stat().money < -plan.money) {
    return Refuse(ShopResultCode::kRechargeNoMoney, "not enough mesos");
  }
  auto change = inventory::PlanRecharge(character, position, item_id,
                                        entry->max_per_slot, now);
  if (!change) {
    return Refuse(ShopResultCode::kSellIncorrectRequest, "the plan failed");
  }
  plan.change = *change;
  return plan;
}

}  // namespace lonems::game::shop
