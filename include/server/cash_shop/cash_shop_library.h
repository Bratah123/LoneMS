#ifndef LONEMS_SERVER_CASH_SHOP_CASH_SHOP_LIBRARY_H_
#define LONEMS_SERVER_CASH_SHOP_CASH_SHOP_LIBRARY_H_

#include <cstddef>
#include <filesystem>
#include <string_view>

#include "game/cash_shop/cash_shop.h"
#include "game/cash_shop/cash_shop_loader.h"
#include "server/data_library.h"

namespace lonems::server {

// LP 365 room kept for the CharacterData, the largest character it allows
inline constexpr size_t kSetCashShopCharacterDataReserve = size_t{24} * 1024;

struct CashShopLibraryTraits {
  using Info = game::cash_shop::CashShopInfo;
  using LoadResult = game::cash_shop::CashShopLoadResult;
  static constexpr std::string_view kThreadLabel = "[CashShop] reload thread";

  // An error too when LP 365 would not fit with the CharacterData reserve
  [[nodiscard]] static LoadResult Load(const std::filesystem::path& root);
};

extern template class DataLibrary<CashShopLibraryTraits>;
using CashShopLibrary = DataLibrary<CashShopLibraryTraits>;

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CASH_SHOP_CASH_SHOP_LIBRARY_H_
