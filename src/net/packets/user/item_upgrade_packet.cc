#include "net/packets/user/item_upgrade_packet.h"

#include <cstdint>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::user {

namespace {

// 0x145F680 reads a u32 and a u8 after the equip id and drops both
constexpr uint32_t kUnusedItemUpgradeValue = 0;
constexpr uint8_t kUnusedItemUpgradeFlag = 0;

}  // namespace

OutPacket UserShowItemUpgradeEffect(const uint32_t character_id,
                                    const ItemUpgradeEffect& effect) {
  OutPacket packet(opcode::Server::kUserShowItemUpgradeEffect);
  packet.Encode4(character_id);
  packet.Encode1(static_cast<uint8_t>(effect.result));
  packet.Encode1(effect.enchant_dlg ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(effect.scroll_id));
  packet.Encode4(static_cast<uint32_t>(effect.equip_id));
  packet.Encode4(kUnusedItemUpgradeValue);
  packet.Encode1(kUnusedItemUpgradeFlag);
  packet.Encode1(effect.enchant_extra ? 1 : 0);
  return packet;
}

}  // namespace lonems::net::packets::user
