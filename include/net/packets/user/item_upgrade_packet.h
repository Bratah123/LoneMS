#ifndef LONEMS_NET_PACKETS_USER_ITEM_UPGRADE_PACKET_H_
#define LONEMS_NET_PACKETS_USER_ITEM_UPGRADE_PACKET_H_

#include <cstdint>

#include "game/constants/enchant_constants.h"
#include "net/packet.h"

namespace lonems::net::packets::user {

// What CUser::ShowItemUpgradeEffect 0x145F680 shows
struct ItemUpgradeEffect {
  game::constants::ItemUpgradeResult result =
      game::constants::ItemUpgradeResult::kFail;
  // The request's enchant flag. 1 with no CUIEnchantDlg disconnects the user
  bool enchant_dlg = false;
  int32_t scroll_id = 0;
  int32_t equip_id = 0;
  // CUIEnchantDlg::SetResult a4, the request's u16 extra
  bool enchant_extra = false;
};

// LP 445, to the field with the user included
[[nodiscard]] OutPacket UserShowItemUpgradeEffect(
    uint32_t character_id, const ItemUpgradeEffect& effect);

}  // namespace lonems::net::packets::user

#endif  // LONEMS_NET_PACKETS_USER_ITEM_UPGRADE_PACKET_H_
