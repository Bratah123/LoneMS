#include "net/packets/equipment_enchant/equipment_enchant_packet.h"

#include <cstdint>
#include <span>

#include "game/constants/item/enchant_constants.h"
#include "game/item/equipment_enchant.h"
#include "game/item/item_slot.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::equipment_enchant {

namespace {

using game::constants::EquipmentEnchantResult;

[[nodiscard]] OutPacket Make(const EquipmentEnchantResult sub) {
  OutPacket packet(opcode::Server::kEquipmentEnchant);
  packet.Encode1(static_cast<uint8_t>(sub));
  return packet;
}

}  // namespace

OutPacket ScrollUpgradeDisplay(
    const bool fever, const std::span<const game::item::ScrollUnit> units) {
  OutPacket packet = Make(EquipmentEnchantResult::kScrollUpgradeDisplay);
  packet.Encode1(fever ? 1 : 0);
  packet.Encode1(static_cast<uint8_t>(units.size()));
  for (const game::item::ScrollUnit& unit : units) {
    packet.Encode4(static_cast<uint32_t>(unit.icon));
    packet.EncodeStr(unit.name);
    unit.option.Encode(packet);
    packet.Encode4(static_cast<uint32_t>(unit.cost));
  }
  return packet;
}

OutPacket ScrollUpgradeFever(const bool fever) {
  OutPacket packet = Make(EquipmentEnchantResult::kScrollUpgradeFever);
  packet.Encode1(fever ? 1 : 0);
  return packet;
}

OutPacket HyperUpgradeDisplay(const HyperUpgradeDisplayInfo& info) {
  OutPacket packet = Make(EquipmentEnchantResult::kHyperUpgradeDisplay);
  packet.Encode1(info.downgrade ? 1 : 0);
  packet.Encode8(static_cast<uint64_t>(info.meso));
  packet.Encode4(static_cast<uint32_t>(info.success_permille));
  packet.Encode4(static_cast<uint32_t>(info.destroy_permille_of_failures));
  packet.Encode1(info.mini_game_disabled ? 1 : 0);
  info.option.Encode(packet);
  return packet;
}

OutPacket MiniGameDisplay(const uint8_t game_type, const uint32_t seed) {
  OutPacket packet = Make(EquipmentEnchantResult::kMiniGameDisplay);
  packet.Encode1(game_type);
  packet.Encode4(seed);
  return packet;
}

OutPacket ScrollUpgradeResult(const bool fever,
                              const game::constants::ScrollUpgradeResult result,
                              const game::item::ItemSlot& before,
                              const game::item::ItemSlot& after) {
  OutPacket packet = Make(EquipmentEnchantResult::kScrollUpgradeResult);
  packet.Encode1(fever ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(result));
  game::item::Encode(packet, before);
  game::item::Encode(packet, after);
  return packet;
}

OutPacket HyperUpgradeResult(const game::constants::HyperUpgradeResult result,
                             const bool destroyed,
                             const game::item::ItemSlot& before,
                             const game::item::ItemSlot& after) {
  OutPacket packet = Make(EquipmentEnchantResult::kHyperUpgradeResult);
  packet.Encode4(static_cast<uint32_t>(result));
  packet.Encode1(destroyed ? 1 : 0);
  game::item::Encode(packet, before);
  if (!destroyed) {
    game::item::Encode(packet, after);
  }
  return packet;
}

OutPacket TransmissionResult(const game::item::ItemSlot& item,
                             const game::item::ItemSlot& trace) {
  OutPacket packet = Make(EquipmentEnchantResult::kTransmissionResult);
  game::item::Encode(packet, item);
  game::item::Encode(packet, trace);
  return packet;
}

OutPacket UnknownFailResult(const bool dead) {
  OutPacket packet = Make(EquipmentEnchantResult::kUnknownFailResult);
  packet.Encode1(dead ? 1 : 0);
  return packet;
}

}  // namespace lonems::net::packets::equipment_enchant
