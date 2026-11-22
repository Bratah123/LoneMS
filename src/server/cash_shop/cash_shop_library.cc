#include "server/cash_shop/cash_shop_library.h"

#include <filesystem>
#include <format>

#include "game/cash_shop/cash_shop.h"
#include "game/cash_shop/cash_shop_loader.h"
#include "net/packet.h"
#include "net/packets/stage/stage_packet.h"
#include "server/data_library.h"

namespace lonems::server {

CashShopLibraryTraits::LoadResult CashShopLibraryTraits::Load(
    const std::filesystem::path& root) {
  game::cash_shop::CashShopLoadResult result =
      game::cash_shop::LoadCashShopInfo(root);
  if (!result.errors.empty() || result.info == nullptr) {
    return result;
  }
  result.set_cash_shop_bytes =
      net::packets::stage::SetCashShopSizeWithoutCharacterData(*result.info);
  if (result.set_cash_shop_bytes + kSetCashShopCharacterDataReserve >
      net::kMaxSendPacketSize) {
    result.errors.push_back(
        {.path = (root / game::cash_shop::kCommodityFileName).generic_string(),
         .line = 0,
         .key = "on_sale",
         .message = std::format(
             "LP 365 SetCashShop is {} bytes without CharacterData, more "
             "than the {} left after the {} kept for CharacterData. Put "
             "fewer commodities on sale",
             result.set_cash_shop_bytes,
             net::kMaxSendPacketSize - kSetCashShopCharacterDataReserve,
             kSetCashShopCharacterDataReserve)});
    result.info = nullptr;
  }
  return result;
}

template class DataLibrary<CashShopLibraryTraits>;

}  // namespace lonems::server
