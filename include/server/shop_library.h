#ifndef LONEMS_SERVER_SHOP_LIBRARY_H_
#define LONEMS_SERVER_SHOP_LIBRARY_H_

#include <filesystem>
#include <string_view>

#include "game/shop/shop.h"
#include "server/data_library.h"

namespace lonems::server {

struct ShopLibraryTraits {
  using Info = game::shop::ShopInfo;
  using LoadResult = game::shop::ShopLoadResult;
  static constexpr std::string_view kThreadLabel = "[Shop] reload thread";

  [[nodiscard]] static LoadResult Load(const std::filesystem::path& root);
};

extern template class DataLibrary<ShopLibraryTraits>;
using ShopLibrary = DataLibrary<ShopLibraryTraits>;

}  // namespace lonems::server

#endif  // LONEMS_SERVER_SHOP_LIBRARY_H_
