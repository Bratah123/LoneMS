#ifndef LONEMS_NET_PACKETS_EQUIPMENT_ENCHANT_EQUIPMENT_ENCHANT_PACKET_H_
#define LONEMS_NET_PACKETS_EQUIPMENT_ENCHANT_EQUIPMENT_ENCHANT_PACKET_H_

#include <cstdint>
#include <span>

#include "game/constants/item/enchant_constants.h"
#include "game/item/equipment_enchant.h"
#include "game/item/item_slot.h"
#include "net/packet.h"

namespace lonems::net::packets::equipment_enchant {

// LP 319/50 _OnScrollUpgradeDisplay 0x721C40 + _ResetScrollInfo 0x721AC0
[[nodiscard]] OutPacket ScrollUpgradeDisplay(
    bool fever, std::span<const game::item::ScrollUnit> units);

// LP 319/51 CEquipmentEnchantTabScroll::_OnScrollUpgradeDisplay 0x721C40 a3 1
[[nodiscard]] OutPacket ScrollUpgradeFever(bool fever);

// What _OnHyperUpgradeDisplay 0x71CDE0 shows
struct HyperUpgradeDisplayInfo {
  bool downgrade = false;
  int64_t meso = 0;
  int32_t success_permille = 0;
  int32_t destroy_permille_of_failures = 0;
  bool mini_game_disabled = false;
  game::item::UpgradeOption option;
};

// LP 319/52
[[nodiscard]] OutPacket HyperUpgradeDisplay(
    const HyperUpgradeDisplayInfo& info);

// LP 319/53 _OnMiniGameDisplay 0x71D0A0
[[nodiscard]] OutPacket MiniGameDisplay(uint8_t game_type, uint32_t seed);

// LP 319/100 CUIEquipmentEnchant::_ShowScrollUpgradeResult 0xEB5B10
[[nodiscard]] OutPacket ScrollUpgradeResult(
    bool fever, game::constants::ScrollUpgradeResult result,
    const game::item::ItemSlot& before, const game::item::ItemSlot& after);

// LP 319/101 _ShowHyperUpgradeResult 0xEB5E20. after is read when not destroyed
[[nodiscard]] OutPacket HyperUpgradeResult(
    game::constants::HyperUpgradeResult result, bool destroyed,
    const game::item::ItemSlot& before, const game::item::ItemSlot& after);

// LP 319/103 _ShowTransmissionResult 0xEB6090
[[nodiscard]] OutPacket TransmissionResult(const game::item::ItemSlot& item,
                                           const game::item::ItemSlot& trace);

// LP 319/104 _ShowUnknownFailResult 0xEB4020. Set with the user dead: 74
[[nodiscard]] OutPacket UnknownFailResult(bool dead);

}  // namespace lonems::net::packets::equipment_enchant

#endif  // LONEMS_NET_PACKETS_EQUIPMENT_ENCHANT_EQUIPMENT_ENCHANT_PACKET_H_
