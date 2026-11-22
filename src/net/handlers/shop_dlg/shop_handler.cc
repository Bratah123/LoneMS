#include <cstdint>
#include <utility>

#include "game/shop/shop.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/inventory/user_shop.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CShopDlg::SendBuyRequest 0xC5FC70, SendSellRequest 0xC582B0,
// SendRechargeRequest 0xC57C40 and SetRet 0xC57B80
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserShopRequest) {
  const auto mode = static_cast<game::shop::ShopRequest>(packet.Decode1());
  switch (mode) {
    case game::shop::ShopRequest::kBuy: {
      game::shop::ShopBuyRequest request;
      request.index = packet.Decode2();
      request.item_id = static_cast<int32_t>(packet.Decode4());
      request.count = packet.Decode2();
      request.unit_price = static_cast<int32_t>(packet.Decode4());
      if (!packet.failed()) {
        client.shop().ShopBuy(request);
        return;
      }
      break;
    }
    case game::shop::ShopRequest::kSell: {
      game::shop::ShopSellRequest request;
      request.position = static_cast<int16_t>(packet.Decode2());
      request.item_id = static_cast<int32_t>(packet.Decode4());
      request.count = packet.Decode2();
      if (!packet.failed()) {
        client.shop().ShopSell(request);
        return;
      }
      break;
    }
    case game::shop::ShopRequest::kRecharge: {
      const auto position = static_cast<int16_t>(packet.Decode2());
      if (!packet.failed()) {
        client.shop().ShopRecharge(position);
        return;
      }
      break;
    }
    case game::shop::ShopRequest::kClose:
      client.shop().CloseShop();
      return;
    case game::shop::ShopRequest::kStarCoinRes:
      break;
  }
  util::LogWarn("[Shop] {} sent a bad CP 137 (mode {}, {} bytes)",
                client.character_id(), std::to_underlying(mode),
                packet.remaining());
}

}  // namespace lonems::server
