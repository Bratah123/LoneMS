#ifndef LONEMS_NET_PACKETS_EGO_EQUIP_EGO_EQUIP_PACKET_H_
#define LONEMS_NET_PACKETS_EGO_EQUIP_EGO_EQUIP_PACKET_H_

#include <cstdint>
#include <string_view>

#include "game/item/zero_weapon.h"
#include "net/packet.h"

namespace lonems::net::packets::ego_equip {

// LP 1199, CUIEgoEquip::OnComplteGaugePacket 0xE9B650 reads nothing
[[nodiscard]] OutPacket EgoEquipGaugeCompleteReturn();

struct EgoEquipCostInfo {
  game::item::EgoEquipCostIndex index =
      game::item::EgoEquipCostIndex::kPotential;
  game::item::EgoEquipCost cost;
  // The CP 538 byte: index 1 then asks StringPool 11441 and sends CP 537
  bool confirm = false;
  // Greys the index 1 button out after CheckButton
  bool disable = false;
};

// LP 1200, CUIEgoEquip::OnCreateUpgradeItemCostInfo 0xE97530
[[nodiscard]] OutPacket EgoEquipCreateUpgradeItemCostInfo(
    const EgoEquipCostInfo& info);

// LP 1201, CUIEgoEquip::OnCheckUpgradeItemResult 0xE97DC0. A message shows
[[nodiscard]] OutPacket EgoEquipCheckUpgradeItemResult(bool ok,
                                                       std::string_view message,
                                                       uint32_t visible_index);

// LP 1202, CUIEgoEquip::OnItemUpgradeEffect 0xE97EC0
[[nodiscard]] OutPacket EgoEquipItemUpgradeEffect(bool success, bool fade);

}  // namespace lonems::net::packets::ego_equip

#endif  // LONEMS_NET_PACKETS_EGO_EQUIP_EGO_EQUIP_PACKET_H_
