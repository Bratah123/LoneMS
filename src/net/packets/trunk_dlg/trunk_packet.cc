#include "net/packets/trunk_dlg/trunk_packet.h"

#include <cstddef>
#include <cstdint>
#include <span>

#include "game/constants/item/trunk_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "world/trunk/trunk.h"

namespace lonems::net::packets::trunk_dlg {

namespace {

using game::constants::kTrunkFlagMoney;
using game::constants::kTrunkFlagTypes;
using game::constants::kTrunkItemTypeCount;
using game::constants::TrunkResult;

// CTrunkDlg::SetGetItems 0xDA2170
void EncodeBody(OutPacket& packet, const world::trunk::Trunk& trunk,
                const uint64_t flags) {
  packet.Encode1(trunk.slot_count());
  packet.Encode8(flags);
  if ((flags & kTrunkFlagMoney) != 0) {
    packet.Encode8(static_cast<uint64_t>(trunk.money()));
  }
  for (size_t index = 0; index < kTrunkItemTypeCount; ++index) {
    if ((flags & kTrunkFlagTypes[index]) == 0) {
      continue;
    }
    const std::span<const game::inventory::InventoryItem> items =
        trunk.items(static_cast<uint8_t>(index + 1));
    packet.Encode1(static_cast<uint8_t>(items.size()));
    for (const game::inventory::InventoryItem& item : items) {
      game::item::Encode(packet, item.item);
    }
  }
}

}  // namespace

OutPacket OpenTrunkDlg(const int32_t npc_template_id,
                       const world::trunk::Trunk& trunk) {
  OutPacket packet(opcode::Server::kTrunkResult);
  packet.Encode1(static_cast<uint8_t>(TrunkResult::kOpenTrunkDlg));
  packet.Encode4(static_cast<uint32_t>(npc_template_id));
  EncodeBody(packet, trunk, game::constants::kTrunkFlagAll);
  return packet;
}

OutPacket TrunkItems(const TrunkResult result, const world::trunk::Trunk& trunk,
                     const uint64_t flags) {
  OutPacket packet(opcode::Server::kTrunkResult);
  packet.Encode1(static_cast<uint8_t>(result));
  EncodeBody(packet, trunk, flags);
  return packet;
}

OutPacket TrunkRefused(const TrunkResult result) {
  OutPacket packet(opcode::Server::kTrunkResult);
  packet.Encode1(static_cast<uint8_t>(result));
  return packet;
}

}  // namespace lonems::net::packets::trunk_dlg
