#ifndef LONEMS_GAME_CASH_SHOP_CASH_SHOP_LOADER_H_
#define LONEMS_GAME_CASH_SHOP_CASH_SHOP_LOADER_H_

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "game/cash_shop/cash_shop.h"

namespace lonems::game::cash_shop {

// Every SN outside a tab, and any [home] of a test catalog
inline constexpr std::string_view kCommodityFileName = "commodity.toml";
// The [home] lists
inline constexpr std::string_view kHomeFileName = "home.toml";
// One file per top tab of the window
inline constexpr std::string_view kTabsDirName = "tabs";

struct CashShopLoadError {
  std::string path;
  int32_t line = 0;
  std::string key;
  std::string message;

  [[nodiscard]] std::string ToString() const;
};

struct CashShopLoadResult {
  std::shared_ptr<const CashShopInfo> info;
  std::vector<CashShopLoadError> errors;
  std::vector<std::string> warnings;
  // LP 365 without CharacterData, set by the library that checks the budget
  size_t set_cash_shop_bytes = 0;
};

// LONEMS_CASH_SHOP_DIR, else data/cash_shop under LONEMS_DATA_DIR
[[nodiscard]] std::filesystem::path CashShopRootFromEnvironment();

// Reads root's files and checks them against ItemInfo and Category.img
[[nodiscard]] CashShopLoadResult LoadCashShopInfo(
    const std::filesystem::path& root);

}  // namespace lonems::game::cash_shop

#endif  // LONEMS_GAME_CASH_SHOP_CASH_SHOP_LOADER_H_
