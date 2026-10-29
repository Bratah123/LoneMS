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
#include <utility>
#include <vector>

#include "game/cash_shop/cash_shop.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "wz/game_data.h"
#include "wz/item_info.h"
#include "wz/wz_package.h"

namespace lonems::game::cash_shop {

namespace {

// CCashShop::LoadData 0x5D11D0 disconnects (0x22000006) when an SN in this
// range has a category pair sub_5B3540 does not find in Etc/Category.img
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

class FileLoader {
 public:
  FileLoader(std::string path, std::vector<CashShopLoadError>& errors)
      : path_(std::move(path)), errors_(errors) {}

  void Error(const toml::node& node, const std::string_view key,
             std::string message) {
    Error(static_cast<int32_t>(node.source().begin.line), key,
          std::move(message));
  }
  void Error(const int32_t line, const std::string_view key,
             std::string message) {
    errors_.push_back({.path = path_,
                       .line = line,
                       .key = std::string(key),
                       .message = std::move(message)});
  }

  [[nodiscard]] const std::string& path() const { return path_; }

  void CheckKeys(const toml::table& table) {
    for (auto&& [key, node] : table) {
      if (!std::ranges::contains(kCommodityKeys, key.str())) {
        std::string valid;
        for (const std::string_view name : kCommodityKeys) {
          valid += valid.empty() ? "" : ", ";
          valid += name;
        }
        Error(node, key.str(),
              std::format("unknown key in a commodity (valid: {})", valid));
      }
    }
  }

  template <typename T>
  std::optional<T> Int(const toml::table& table, const std::string_view key,
                       const int64_t min, const int64_t max) {
    const toml::node* node = table.get(key);
    if (node == nullptr) {
      return std::nullopt;
    }
    const std::optional<int64_t> value = node->value_exact<int64_t>();
    if (!value) {
      Error(*node, key, "must be an integer");
      return std::nullopt;
    }
    if (*value < min || *value > max) {
      Error(*node, key,
            std::format("{} is out of range {}..{}", *value, min, max));
      return std::nullopt;
    }
    return static_cast<T>(*value);
  }

  std::optional<bool> Bool(const toml::table& table,
                           const std::string_view key) {
    const toml::node* node = table.get(key);
    if (node == nullptr) {
      return std::nullopt;
    }
    const std::optional<bool> value = node->value_exact<bool>();
    if (!value) {
      Error(*node, key, "must be true or false");
    }
    return value;
  }

  std::optional<int64_t> Time(const toml::table& table,
                              const std::string_view key) {
    const toml::node* node = table.get(key);
    if (node == nullptr) {
      return std::nullopt;
    }
    const toml::value<toml::date_time>* time = node->as_date_time();
    if (time == nullptr) {
      Error(*node, key, "must be a date and time, like 2026-11-01T00:00:00Z");
      return std::nullopt;
    }
    const auto date =
        std::chrono::year_month_day(std::chrono::year(time->get().date.year),
                                    std::chrono::month(time->get().date.month),
                                    std::chrono::day(time->get().date.day));
    if (!date.ok()) {
      Error(*node, key, "is not a valid date");
      return std::nullopt;
    }
    const int64_t days = std::chrono::sys_days(date).time_since_epoch().count();
    const toml::time& clock = time->get().time;
    int64_t millis =
        (((days * 24 + clock.hour) * 60 + clock.minute) * 60 + clock.second) *
            1000 +
        clock.nanosecond / 1'000'000;
    if (time->get().offset) {
      millis -= int64_t{time->get().offset->minutes} * 60'000;
    }
    return millis;
  }

 private:
  std::string path_;
  std::vector<CashShopLoadError>& errors_;
};

// Names of the top nodes over each Category.img Category, which the client
// files under no name of its own
constexpr std::array<std::string_view, 8> kTopCategoryNames = {
    "Event",  "Enhancement", "Convenience", "Equip",
    "Beauty", "Pet",         "Game",        "Rental"};

std::vector<CashShopCategory> LoadCategories() {
  std::vector<CashShopCategory> categories;
  const wz::WzPackage* etc = wz::GameData::Get().package("Etc.wz");
  if (etc == nullptr) {
    return categories;
  }
  for (const wz::WzProperty entry : etc->root().Resolve("Category.img")) {
    categories.push_back({.category = entry.GetInt("Category", -1),
                          .sub = entry.GetInt("CategorySub", -1),
                          .name = std::string(entry["Name"].GetString())});
  }
  for (size_t i = 0; i < kTopCategoryNames.size(); ++i) {
    categories.push_back({.category = static_cast<int32_t>(i + 1),
                          .sub = kTopCategoryNode,
                          .name = std::string(kTopCategoryNames[i])});
  }
  return categories;
}

bool HasCategoryPair(const std::span<const CashShopCategory> categories,
                     const int32_t category, const int32_t sub) {
  return std::ranges::any_of(categories, [&](const CashShopCategory& entry) {
    return entry.category == category && entry.sub == sub;
  });
}

void LoadHomeLists(FileLoader& loader, const toml::table& home,
                   const std::span<const Commodity> commodities,
                   CashShopWindow& window) {
  for (auto&& [key, node] : home) {
    const auto* const found = std::ranges::find(kHomeListKeys, key.str());
    if (found == kHomeListKeys.end()) {
      std::string valid;
      for (const std::string_view name : kHomeListKeys) {
        valid += valid.empty() ? "" : ", ";
        valid += name;
      }
      loader.Error(node, key.str(),
                   std::format("unknown key in [home] (valid: {})", valid));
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
      const auto commodity =
          std::ranges::lower_bound(commodities, sn, {}, &Commodity::sn);
      if (commodity == commodities.end() || commodity->sn != sn) {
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
    FileLoader& loader, const toml::table& row,
    const std::span<const CashShopCategory> categories) {
  constexpr int64_t kMaxU16 = std::numeric_limits<uint16_t>::max();
  constexpr int64_t kMaxU8 = std::numeric_limits<uint8_t>::max();
  constexpr int64_t kMaxI32 = std::numeric_limits<int32_t>::max();
  const auto line = static_cast<int32_t>(row.source().begin.line);
  loader.CheckKeys(row);
  Commodity commodity;
  commodity.line = line;
  const std::optional<int32_t> sn = loader.Int<int32_t>(row, "sn", 1, kMaxI32);
  const std::optional<int32_t> item =
      loader.Int<int32_t>(row, "item", 1, kMaxI32);
  const std::optional<int32_t> price =
      loader.Int<int32_t>(row, "price", 1, kMaxI32);
  if (!sn || !item || !price) {
    if (!row.contains("sn") || !row.contains("item") ||
        !row.contains("price")) {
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
  if (item_template->cash() == 0) {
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

}  // namespace

std::string CashShopLoadError::ToString() const {
  return std::format("{}:{}: {}: {}", path, line, key, message);
}

std::filesystem::path CashShopRootFromEnvironment() {
  if (const char* root = std::getenv("LONEMS_CASH_SHOP_DIR");
      root != nullptr && *root != '\0') {
    return root;
  }
  const char* data = std::getenv("LONEMS_DATA_DIR");
  const std::filesystem::path root =
      data != nullptr && *data != '\0' ? data : LONEMS_DATA_DIR;
  return root / "cash_shop";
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
  toml::parse_result parsed = toml::parse_file(Path(file));
  if (!parsed) {
    const toml::parse_error& parse_error = parsed.error();
    loader.Error(static_cast<int32_t>(parse_error.source().begin.line), "",
                 std::string(parse_error.description()));
    return result;
  }
  const toml::table& table = parsed.table();
  for (auto&& [key, node] : table) {
    if (key.str() != "commodity" && key.str() != "home") {
      loader.Error(node, key.str(), "unknown key (valid: commodity, home)");
    }
  }
  const toml::array* rows = table["commodity"].as_array();
  if (rows == nullptr) {
    loader.Error(1, "commodity", "must be an array of commodities");
    return result;
  }
  std::vector<CashShopCategory> categories = LoadCategories();
  std::vector<Commodity> commodities;
  commodities.reserve(rows->size());
  for (const toml::node& node : *rows) {
    const toml::table* row = node.as_table();
    if (row == nullptr) {
      loader.Error(node, "commodity", "each entry must be a table");
      continue;
    }
    if (std::optional<Commodity> commodity =
            LoadCommodity(loader, *row, categories)) {
      commodities.push_back(*commodity);
    }
  }
  std::ranges::sort(commodities, {}, &Commodity::sn);
  for (size_t i = 1; i < commodities.size(); ++i) {
    if (commodities[i].sn == commodities[i - 1].sn) {
      loader.Error(commodities[i].line, "sn",
                   std::format("SN {} is also on line {}", commodities[i].sn,
                               commodities[i - 1].line));
    }
  }
  CashShopWindow window;
  if (const toml::node* home = table.get("home")) {
    if (const toml::table* home_table = home->as_table()) {
      LoadHomeLists(loader, *home_table, commodities, window);
    } else {
      loader.Error(*home, "home", "must be a table of SN lists");
    }
  }
  window.categories = std::move(categories);
  if (result.errors.empty()) {
    result.info = std::make_shared<const CashShopInfo>(std::move(commodities),
                                                       std::move(window));
  }
  return result;
}

}  // namespace lonems::game::cash_shop
