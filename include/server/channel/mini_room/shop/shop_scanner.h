#ifndef LONEMS_SERVER_CHANNEL_MINI_ROOM_SHOP_SHOP_SCANNER_H_
#define LONEMS_SERVER_CHANNEL_MINI_ROOM_SHOP_SHOP_SCANNER_H_

#include <cstdint>

#include "game/mini_room/shop/shop_scanner.h"

namespace lonems::game::inventory {
enum class InventoryType : uint8_t;
}
namespace lonems::net {
class InPacket;
}
namespace lonems::user {
class User;
}
namespace lonems::server {
class ChannelServer;

[[nodiscard]] bool IsShopScannerCashItem(int32_t item_id);
void UseShopScanner(ChannelServer& server, user::User& user,
                    net::InPacket& packet, int16_t position, int32_t item_id,
                    game::inventory::InventoryType tab);
void EnterLinkedShop(ChannelServer& server, user::User& user,
                     const game::mini_room::ShopLink& link);

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_MINI_ROOM_SHOP_SHOP_SCANNER_H_
