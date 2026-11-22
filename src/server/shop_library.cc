#include "server/shop_library.h"

#include <filesystem>

#include "game/shop/shop.h"
#include "server/data_library.h"

namespace lonems::server {

ShopLibraryTraits::LoadResult ShopLibraryTraits::Load(
    const std::filesystem::path& root) {
  return game::shop::LoadShopInfo(root);
}

template class DataLibrary<ShopLibraryTraits>;

}  // namespace lonems::server
