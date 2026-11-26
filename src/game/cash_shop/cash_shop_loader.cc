#include "game/cash_shop/cash_shop_loader.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <toml++/toml.hpp>
#include <unordered_map>
#include <utility>
#include <vector>

#include "game/cash_shop/cash_shop.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "util/find.h"
#include "util/toml_reader.h"
#include "wz/game_data.h"
#include "wz/item_info.h"
#include "wz/wz_package.h"

namespace lonems::game::cash_shop {

namespace {

// CCashShop::LoadData 0x5D11D0 disconnects on an SN with no Category.img pair
constexpr int32_t kCategorySnFirst = 10000000;
constexpr int32_t kCategorySnEnd = 80000000;
constexpr int32_t kCategorySnDivisor = 10000000;
constexpr int32_t kCategorySubSnDivisor = 100000;
constexpr int32_t kCategoryRadix = 10;
constexpr int32_t kCategorySubRadix = 100;

constexpr std::array<std::string_view, 19> kCommodityKeys = {
    "sn",         "item",      "count",      "price",    "period",
    "priority",   "bonus",     "gender",     "on_sale",  "class",
    "req_pop",    "req_level", "pb_cash",    "pb_point", "pb_gift",
    "refundable", "currency",  "sell_start", "sell_end"};

// The [home] keys, in CashShopHomeList order
constexpr std::array<std::string_view, kCashShopHomeListCount> kHomeListKeys = {
    "banner", "top_sellers", "special_items", "featured", "special_sale"};

std::string Path(const std::filesystem::path& path) {
  return path.generic_string();
}

// A commodity table, with the [defaults] of its file behind it
struct CommodityRow {
  const toml::table& table;
  const toml::table* defaults = nullptr;

  [[nodiscard]] const toml::node* get(const std::string_view key) const {
    const toml::node* node = table.get(key);
    return node != nullptr || defaults == nullptr ? node : defaults->get(key);
  }
};

uint64_t PackCategoryPair(const int32_t category, const int32_t sub) {
  return (static_cast<uint64_t>(static_cast<uint32_t>(category)) << 32) |
         static_cast<uint32_t>(sub);
}

using CategorySnPair = uint64_t;

using FileLoader = util::TomlReader<CashShopLoadError>;

std::vector<CategorySnPair> LoadCategoryPairs() {
  std::vector<CategorySnPair> pairs;
  const wz::WzPackage* etc = wz::GameData::Get().package("Etc.wz");
  if (etc == nullptr) {
    return pairs;
  }
  for (const wz::WzProperty entry : etc->root().Resolve("Category.img")) {
    pairs.push_back(PackCategoryPair(entry.GetInt("Category", -1),
                                     entry.GetInt("CategorySub", -1)));
  }
  std::ranges::sort(pairs);
  const auto [last, end] = std::ranges::unique(pairs);
  pairs.erase(last, end);
  return pairs;
}

bool HasCategoryPair(const std::span<const CategorySnPair> pairs,
                     const int32_t category, const int32_t sub) {
  return std::ranges::binary_search(pairs, PackCategoryPair(category, sub));
}

void LoadHomeLists(FileLoader& loader, const toml::table& home,
                   const std::span<const Commodity> commodities,
                   CashShopWindow& window) {
  for (auto&& [key, node] : home) {
    const auto* const found = std::ranges::find(kHomeListKeys, key.str());
    if (found == kHomeListKeys.end()) {
      loader.Error(node, key.str(),
                   std::format("unknown key in [home] (valid: {})",
                               util::JoinKeys(kHomeListKeys)));
      continue;
    }
    const toml::array* list = node.as_array();
    if (list == nullptr) {
      loader.Error(node, key.str(), "must be a list of SNs");
      continue;
    }
    if (list->size() > kMaxCashShopListEntries) {
      loader.Error(node, key.str(),
                   std::format("lists {} SNs, more than {}", list->size(),
                               kMaxCashShopListEntries));
      continue;
    }
    std::vector<int32_t>& sns = window.home_lists[static_cast<size_t>(
        std::distance(kHomeListKeys.begin(), found))];
    for (const toml::node& entry : *list) {
      const int64_t sn = entry.value_exact<int64_t>().value_or(0);
      const Commodity* const commodity =
          util::FindSorted(commodities, sn, &Commodity::sn);
      if (commodity == nullptr) {
        loader.Error(entry, key.str(), "is not the SN of a commodity");
        continue;
      }
      if (!IsWindowListable(*commodity)) {
        loader.Error(entry, key.str(),
                     std::format("SN {} is not on sale or cannot be listed",
                                 commodity->sn));
        continue;
      }
      sns.push_back(commodity->sn);
    }
  }
}

std::optional<CommodityGender> ParseGender(const std::string_view text) {
  if (text == "male") {
    return CommodityGender::kMale;
  }
  if (text == "female") {
    return CommodityGender::kFemale;
  }
  if (text == "both") {
    return CommodityGender::kBoth;
  }
  return std::nullopt;
}

std::optional<CashCurrency> ParseCurrency(const std::string_view text) {
  if (text == "nx_credit") {
    return CashCurrency::kNxCredit;
  }
  if (text == "maple_point") {
    return CashCurrency::kMaplePoint;
  }
  if (text == "nx_prepaid") {
    return CashCurrency::kNxPrepaid;
  }
  return std::nullopt;
}

std::optional<Commodity> LoadCommodity(
    FileLoader& loader, const CommodityRow& row,
    const std::span<const CategorySnPair> categories) {
  constexpr int64_t kMaxU16 = std::numeric_limits<uint16_t>::max();
  constexpr int64_t kMaxU8 = std::numeric_limits<uint8_t>::max();
  constexpr int64_t kMaxI32 = std::numeric_limits<int32_t>::max();
  const auto line = static_cast<int32_t>(row.table.source().begin.line);
  loader.CheckKeys(row.table, kCommodityKeys, "a commodity");
  Commodity commodity;
  const std::optional<int32_t> sn = loader.Int<int32_t>(row, "sn", 1, kMaxI32);
  const std::optional<int32_t> item =
      loader.Int<int32_t>(row, "item", 1, kMaxI32);
  const std::optional<int32_t> price =
      loader.Int<int32_t>(row, "price", 1, kMaxI32);
  if (!sn || !item || !price) {
    if (row.get("sn") == nullptr || row.get("item") == nullptr ||
        row.get("price") == nullptr) {
      loader.Error(line, "", "a commodity needs sn, item and price");
    }
    return std::nullopt;
  }
  commodity.sn = *sn;
  commodity.item_id = *item;
  commodity.price = *price;
  commodity.count = loader.Int<uint16_t>(row, "count", 1, kMaxU16).value_or(1);
  commodity.period =
      loader.Int<uint16_t>(row, "period", 0, kMaxU16).value_or(0);
  commodity.priority =
      loader.Int<uint8_t>(row, "priority", 0, kMaxU8).value_or(0);
  commodity.bonus = loader.Int<uint8_t>(row, "bonus", 0, kMaxU8).value_or(0);
  commodity.commodity_class =
      loader.Int<int8_t>(row, "class", 0, std::numeric_limits<int8_t>::max())
          .value_or(kNoCommodityClass);
  commodity.req_pop =
      loader.Int<uint16_t>(row, "req_pop", 0, kMaxU16).value_or(0);
  commodity.req_level =
      loader.Int<uint16_t>(row, "req_level", 0, kMaxU16).value_or(0);
  commodity.pb_cash =
      loader.Int<uint16_t>(row, "pb_cash", 0, kMaxU16).value_or(0);
  commodity.pb_point =
      loader.Int<uint16_t>(row, "pb_point", 0, kMaxU16).value_or(0);
  commodity.pb_gift =
      loader.Int<uint16_t>(row, "pb_gift", 0, kMaxU16).value_or(0);
  commodity.on_sale = loader.Bool(row, "on_sale").value_or(false);
  commodity.refundable = loader.Bool(row, "refundable").value_or(false);
  commodity.sell_start = loader.Time(row, "sell_start").value_or(0);
  commodity.sell_end = loader.Time(row, "sell_end").value_or(0);
  if (const toml::node* gender = row.get("gender")) {
    const std::optional<std::string> text = gender->value_exact<std::string>();
    const std::optional<CommodityGender> parsed =
        text ? ParseGender(*text) : std::nullopt;
    if (!parsed) {
      loader.Error(*gender, "gender", R"(must be "male", "female" or "both")");
    } else {
      commodity.gender = *parsed;
    }
  }
  if (const toml::node* currency = row.get("currency")) {
    const toml::array* list = currency->as_array();
    uint8_t currencies = 0;
    bool valid = list != nullptr && !list->empty();
    if (list != nullptr) {
      for (const toml::node& entry : *list) {
        const std::optional<std::string> text =
            entry.value_exact<std::string>();
        const std::optional<CashCurrency> parsed =
            text ? ParseCurrency(*text) : std::nullopt;
        valid = valid && parsed.has_value();
        if (parsed) {
          currencies |= CurrencyBit(*parsed);
        }
      }
    }
    if (!valid) {
      loader.Error(*currency, "currency",
                   R"(must list "nx_credit", "maple_point" or "nx_prepaid")");
    } else {
      commodity.currencies = currencies;
    }
  }
  if (commodity.sell_start != 0 && commodity.sell_end != 0 &&
      commodity.sell_start >= commodity.sell_end) {
    loader.Error(line, "sell_end", "must be after sell_start");
  }

  const wz::ItemTemplate* item_template =
      wz::ItemInfo::Get().GetItem(commodity.item_id);
  if (item_template == nullptr) {
    loader.Error(line, "item",
                 std::format("item {} is not in Item.wz", commodity.item_id));
    return std::nullopt;
  }
  if (item_template->cash() == 0 && !item::IsSlotIncItem(commodity.item_id)) {
    loader.Error(line, "item",
                 std::format("item {} is not a cash item", commodity.item_id));
  }
  if (item::IsCashPackageItem(commodity.item_id)) {
    loader.Error(line, "item",
                 std::format("item {} is a package, which is not supported yet",
                             commodity.item_id));
  }
  const int32_t max_count =
      item::GetItemSlotType(commodity.item_id) == item::ItemSlotType::kBundle
          ? item::GetSlotMax(*item_template)
          : 1;
  if (std::cmp_greater(commodity.count, max_count)) {
    loader.Error(line, "count",
                 std::format("{} is more than the {} item {} allows",
                             commodity.count, max_count, commodity.item_id));
  }
  if (commodity.sn >= kCategorySnFirst && commodity.sn < kCategorySnEnd) {
    const int32_t category = commodity.sn / kCategorySnDivisor % kCategoryRadix;
    const int32_t sub =
        commodity.sn / kCategorySubSnDivisor % kCategorySubRadix;
    if (!HasCategoryPair(categories, category, sub)) {
      loader.Error(line, "sn",
                   std::format("SN {} has category {} / {}, which is not in "
                               "Etc/Category.img",
                               commodity.sn, category, sub));
    }
  }
  return commodity;
}

struct CatalogLoad {
  std::vector<CategorySnPair> pairs;
  std::vector<Commodity> commodities;
  // Where each SN was read, to name both lines of a duplicate
  std::unordered_map<int32_t, std::string> seen;
};

std::optional<toml::table> ParseFile(FileLoader& loader) {
  toml::parse_result parsed = toml::parse_file(loader.path());
  if (!parsed) {
    const toml::parse_error& parse_error = parsed.error();
    loader.Error(static_cast<int32_t>(parse_error.source().begin.line), "",
                 parse_error.description());
    return std::nullopt;
  }
  return std::move(parsed).table();
}

// Appends each row, and its SN to sns when it belongs to a tab
void LoadRows(FileLoader& loader, const toml::array& rows,
              const toml::table* defaults, CatalogLoad& catalog,
              std::vector<int32_t>* sns) {
  for (const toml::node& node : rows) {
    const toml::table* row = node.as_table();
    if (row == nullptr) {
      loader.Error(node, "commodity", "each entry must be a table");
      continue;
    }
    std::optional<Commodity> commodity = LoadCommodity(
        loader, {.table = *row, .defaults = defaults}, catalog.pairs);
    if (!commodity) {
      continue;
    }
    const auto line = static_cast<int32_t>(row->source().begin.line);
    const auto [found, inserted] = catalog.seen.try_emplace(
        commodity->sn, std::format("{}:{}", loader.path(), line));
    if (!inserted) {
      loader.Error(
          line, "sn",
          std::format("SN {} is also at {}", commodity->sn, found->second));
      continue;
    }
    if (sns != nullptr) {
      sns->push_back(commodity->sn);
    }
    catalog.commodities.push_back(*commodity);
  }
}

std::optional<CashShopSubTab> LoadSubTab(FileLoader& loader,
                                         const toml::table& table,
                                         const toml::table* defaults,
                                         CatalogLoad& catalog) {
  for (auto&& [key, node] : table) {
    if (key.str() != "name" && key.str() != "commodity") {
      loader.Error(node, key.str(), "unknown key (valid: name, commodity)");
    }
  }
  CashShopSubTab sub;
  const toml::node* name = table.get("name");
  if (name == nullptr || !name->is_string()) {
    loader.Error(static_cast<int32_t>(table.source().begin.line), "name",
                 "a sub tab needs a name");
    return std::nullopt;
  }
  sub.name = name->value_or(std::string{});
  const toml::node* rows = table.get("commodity");
  if (rows == nullptr || !rows->is_array()) {
    loader.Error(static_cast<int32_t>(table.source().begin.line), "commodity",
                 "a sub tab needs a commodity list");
    return std::nullopt;
  }
  LoadRows(loader, *rows->as_array(), defaults, catalog, &sub.sns);
  return sub;
}

void LoadTabFile(FileLoader& loader, const toml::table& table,
                 CatalogLoad& catalog, std::vector<CashShopTab>& tabs) {
  for (auto&& [key, node] : table) {
    if (key.str() != "idx" && key.str() != "name" && key.str() != "defaults" &&
        key.str() != "sub") {
      loader.Error(node, key.str(),
                   "unknown key (valid: idx, name, defaults, sub)");
    }
  }
  CashShopTab tab;
  const std::optional<int64_t> idx = table["idx"].value_exact<int64_t>();
  if (!idx || *idx < kFirstTopCategoryIdx || *idx > kLastTopCategoryIdx ||
      *idx % kCategoryIdxPerTop != 0) {
    loader.Error(
        1, "idx",
        std::format("must be a multiple of {} in {}..{}", kCategoryIdxPerTop,
                    kFirstTopCategoryIdx, kLastTopCategoryIdx));
    return;
  }
  tab.idx = static_cast<int32_t>(*idx);
  if (std::ranges::contains(tabs, tab.idx, &CashShopTab::idx)) {
    loader.Error(1, "idx", std::format("{} is used by another tab", tab.idx));
    return;
  }
  const std::optional<std::string> name =
      table["name"].value_exact<std::string>();
  if (!name) {
    loader.Error(1, "name", "a tab needs a name");
    return;
  }
  tab.name = *name;
  const toml::table* defaults = table["defaults"].as_table();
  if (defaults != nullptr) {
    loader.CheckKeys(*defaults, kCommodityKeys, "a commodity");
  }
  const toml::array* subs = table["sub"].as_array();
  if (subs == nullptr || subs->size() > kMaxCashShopTabSubs) {
    loader.Error(
        1, "sub",
        std::format("a tab needs 1..{} [[sub]] tables", kMaxCashShopTabSubs));
    return;
  }
  for (const toml::node& node : *subs) {
    const toml::table* sub = node.as_table();
    if (sub == nullptr) {
      loader.Error(node, "sub", "each entry must be a table");
      continue;
    }
    if (std::optional<CashShopSubTab> loaded =
            LoadSubTab(loader, *sub, defaults, catalog)) {
      tab.subs.push_back(std::move(*loaded));
    }
  }
  tabs.push_back(std::move(tab));
}

// The tab files in name order, so errors repeat from run to run
std::vector<std::filesystem::path> TabFiles(
    const std::filesystem::path& directory) {
  std::vector<std::filesystem::path> files;
  std::error_code error;
  for (const std::filesystem::directory_entry& entry :
       std::filesystem::directory_iterator(directory, error)) {
    if (entry.path().extension() == ".toml") {
      files.push_back(entry.path());
    }
  }
  std::ranges::sort(files);
  return files;
}

}  // namespace

std::filesystem::path CashShopRootFromEnvironment() {
  return util::DataPathFromEnvironment("LONEMS_CASH_SHOP_DIR", "cash_shop");
}

CashShopLoadResult LoadCashShopInfo(const std::filesystem::path& root) {
  CashShopLoadResult result;
  const std::filesystem::path file = root / kCommodityFileName;
  FileLoader loader(Path(file), result.errors);
  std::error_code error;
  if (!std::filesystem::is_regular_file(file, error)) {
    loader.Error(0, "", "the commodity file does not exist");
    return result;
  }
  const std::optional<toml::table> table = ParseFile(loader);
  if (!table) {
    return result;
  }
  for (auto&& [key, node] : *table) {
    if (key.str() != "commodity" && key.str() != "home") {
      loader.Error(node, key.str(), "unknown key (valid: commodity, home)");
    }
  }
  const toml::array* rows = table->get_as<toml::array>("commodity");
  if (rows == nullptr) {
    loader.Error(1, "commodity", "must be an array of commodities");
    return result;
  }
  CatalogLoad catalog{
      .pairs = LoadCategoryPairs(), .commodities = {}, .seen = {}};
  catalog.commodities.reserve(rows->size());
  LoadRows(loader, *rows, nullptr, catalog, nullptr);
  CashShopWindow window;
  for (const std::filesystem::path& tab_file : TabFiles(root / kTabsDirName)) {
    FileLoader tab_loader(Path(tab_file), result.errors);
    if (const std::optional<toml::table> tab = ParseFile(tab_loader)) {
      LoadTabFile(tab_loader, *tab, catalog, window.tabs);
    }
  }
  std::ranges::sort(catalog.commodities, {}, &Commodity::sn);
  const auto load_home = [&](FileLoader& home_loader, const toml::table& from) {
    if (const toml::node* home = from.get("home")) {
      if (const toml::table* home_table = home->as_table()) {
        LoadHomeLists(home_loader, *home_table, catalog.commodities, window);
      } else {
        home_loader.Error(*home, "home", "must be a table of SN lists");
      }
    }
  };
  load_home(loader, *table);
  const std::filesystem::path home_file = root / kHomeFileName;
  if (std::filesystem::is_regular_file(home_file, error)) {
    FileLoader home_loader(Path(home_file), result.errors);
    if (const std::optional<toml::table> home = ParseFile(home_loader)) {
      load_home(home_loader, *home);
    }
  }
  std::vector<int32_t> tabbed_sns;
  for (const CashShopTab& tab : window.tabs) {
    for (const CashShopSubTab& sub : tab.subs) {
      tabbed_sns.insert(tabbed_sns.end(), sub.sns.begin(), sub.sns.end());
    }
  }
  std::ranges::sort(tabbed_sns);
  const auto [tab_last, tab_end] = std::ranges::unique(tabbed_sns);
  tabbed_sns.erase(tab_last, tab_end);
  size_t untabbed = 0;
  for (const Commodity& commodity : catalog.commodities) {
    if (commodity.on_sale &&
        !std::ranges::binary_search(tabbed_sns, commodity.sn)) {
      ++untabbed;
    }
  }
  if (untabbed != 0) {
    result.warnings.push_back(std::format(
        "{} on-sale commodities are in no tab and only show on Home",
        untabbed));
  }
  if (result.errors.empty()) {
    result.info = std::make_shared<const CashShopInfo>(
        std::move(catalog.commodities), std::move(window));
  }
  return result;
}

}  // namespace lonems::game::cash_shop
