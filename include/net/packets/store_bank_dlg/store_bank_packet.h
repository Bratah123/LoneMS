#ifndef LONEMS_NET_PACKETS_STORE_BANK_DLG_STORE_BANK_PACKET_H_
#define LONEMS_NET_PACKETS_STORE_BANK_DLG_STORE_BANK_PACKET_H_

#include <cstdint>

#include "game/constants/social/mini_room_constants.h"
#include "net/packet.h"

namespace lonems::game::mini_room {
struct EntrustedShop;
}  // namespace lonems::game::mini_room

namespace lonems::net::packets::store_bank_dlg {

// LP 1089 type 41: opens CStoreBankDlg with the closed store's goods
[[nodiscard]] OutPacket OpenStoreBankDlg(
    int32_t npc_template_id, const game::mini_room::EntrustedShop& shop);

// LP 1089 type 42, answering CP 141 0x1F
[[nodiscard]] OutPacket StoreBankFee(int64_t days, int64_t fee);

// LP 1089 type 43: where the store is open, or kStoreBankNoShopField
[[nodiscard]] OutPacket StoreBankShopOpen(int32_t npc_template_id,
                                          int32_t field_id, uint8_t channel);

// LP 1089 type 44, StringPool 4237
[[nodiscard]] OutPacket StoreBankUnavailable();

// LP 1088, answering CP 141 0x20. Clears the dialog's request flag
[[nodiscard]] OutPacket StoreBankGetAllResult(
    game::constants::StoreBankGetAllResult result);

}  // namespace lonems::net::packets::store_bank_dlg

#endif  // LONEMS_NET_PACKETS_STORE_BANK_DLG_STORE_BANK_PACKET_H_
