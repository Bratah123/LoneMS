#ifndef LONEMS_NET_PACKETS_MINI_ROOM_SHOP_SHOP_PACKET_H_
#define LONEMS_NET_PACKETS_MINI_ROOM_SHOP_SHOP_PACKET_H_

#include <span>
#include <string>
#include <string_view>

#include "game/constants/social/mini_room_constants.h"
#include "game/mini_room/mini_room.h"
#include "net/packet.h"

namespace lonems::net::packets::mini_room {

void EncodeShopEnterResult(OutPacket& packet,
                           const game::mini_room::MiniRoom& room,
                           uint8_t my_slot, int64_t now);

// LP 1094/77 OnRefresh 0xBB3CA0. unlock clears the exclusive flag
[[nodiscard]] OutPacket ShopRefresh(const game::mini_room::MiniRoom& room,
                                    bool unlock);
// LP 1094/71 OnBuyResult 0xBB5E80. Leaves the exclusive flag set
[[nodiscard]] OutPacket ShopBuyResult(game::constants::ShopBuyResult result);
// LP 1094/78 OnSoldItemResult 0xBB9C30
[[nodiscard]] OutPacket ShopSoldItem(uint8_t index, uint16_t bundles,
                                     std::string_view buyer);
// LP 1094/79 OnMoveItemToInventory 0xBB3E70 for the item list
[[nodiscard]] OutPacket ShopMoveItemToInventory(uint8_t count, uint16_t index);
// LP 1094/86 SP 11252
[[nodiscard]] OutPacket ShopTradeRestraintItem();

// LP 1094/51 OnArrangeItemResult 0x7043B0
[[nodiscard]] OutPacket EntrustedArrangeItem(int64_t money);
// LP 1094/53 OnWithdrawAllResult 0x705670
[[nodiscard]] OutPacket EntrustedWithdrawAll(
    game::constants::WithdrawAllResult result);
// LP 1094/55 OnWithdrawMoneyResult 0x703C50
[[nodiscard]] OutPacket EntrustedWithdrawMoney(int64_t money);
// LP 1094/57 OnVisitListResult 0x707620
[[nodiscard]] OutPacket EntrustedVisitList(
    std::span<const game::mini_room::EntrustedShopVisit> visits, int64_t now);
// LP 1094/58 OnBlackListResult 0x707AC0
[[nodiscard]] OutPacket EntrustedBlackList(std::span<const std::string> names);

}  // namespace lonems::net::packets::mini_room

#endif  // LONEMS_NET_PACKETS_MINI_ROOM_SHOP_SHOP_PACKET_H_
