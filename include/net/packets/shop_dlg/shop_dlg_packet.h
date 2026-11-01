#ifndef LONEMS_NET_PACKETS_SHOP_DLG_SHOP_DLG_PACKET_H_
#define LONEMS_NET_PACKETS_SHOP_DLG_SHOP_DLG_PACKET_H_

#include <cstdint>
#include <optional>

#include "game/shop/shop.h"
#include "net/packet.h"

namespace lonems::net::packets::shop_dlg {

// CShopDlg::SetShopDlg 0xC629E0, the body of LP 1061 and ShopResult 8
void EncodeShopDlg(OutPacket& packet, const game::shop::NpcShop& shop,
                   int32_t npc_template_id);

// LP 1061. A nonzero pet template opens it through that pet (CP 492)
[[nodiscard]] OutPacket OpenShopDlg(const game::shop::NpcShop& shop,
                                    int32_t npc_template_id,
                                    int32_t pet_template_id);

// LP 1062 with a code that carries nothing, or the u32 of codes 4, 20,
// 21, 23, 27 and 30
[[nodiscard]] OutPacket ShopResult(game::shop::ShopResultCode code,
                                   std::optional<int32_t> value);

// LP 1062 code 0, not a repurchase and not the last of a limited stock
[[nodiscard]] OutPacket ShopBuySuccess();

// LP 1062 code 8, which rebuilds the whole dialog
[[nodiscard]] OutPacket ShopSellSuccess(const game::shop::NpcShop& shop,
                                        int32_t npc_template_id);

}  // namespace lonems::net::packets::shop_dlg

#endif  // LONEMS_NET_PACKETS_SHOP_DLG_SHOP_DLG_PACKET_H_
