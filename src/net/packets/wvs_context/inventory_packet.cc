#include "net/packets/wvs_context/inventory_packet.h"

#include <cstdint>
#include <utility>

#include "game/character/character_data.h"
#include "game/inventory/bag.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item_slot.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "util/log.h"

namespace lonems::net::packets::wvs_context {

namespace {

using game::inventory::InventoryOperationType;

// 0x1708820 byte 3, read once. Only id / 10000 == 223 removals use it
constexpr uint8_t kUnknownInventoryOperationFlag = 0;
// 0x1708820 trailer -> CUserLocal::SetSecondaryStatChangedPoint, not traced
constexpr uint8_t kUnknownSecondaryStatChangedPoint = 0;
// 0x16CF1F0 and 0x16CF220 read the first u8 and drop it
constexpr uint8_t kUnknownArrangeItemResultByte = 0;

}  // namespace

OutPacket InventoryOperation(const game::inventory::InventoryChange& change,
                             const game::character::CharacterData& character,
                             const bool excl_request_sent) {
  OutPacket packet(opcode::Server::kInventoryOperation);
  packet.Encode1(excl_request_sent ? 1 : 0);
  packet.Encode1(static_cast<uint8_t>(change.operations().size()));
  packet.Encode1(kUnknownInventoryOperationFlag);
  for (const game::inventory::InventoryOperation& operation :
       change.operations()) {
    packet.Encode1(static_cast<uint8_t>(std::to_underlying(operation.type)));
    packet.Encode1(static_cast<uint8_t>(std::to_underlying(operation.tab)));
    packet.Encode2(static_cast<uint16_t>(
        game::inventory::IsBagPosition(operation.position)
            ? game::inventory::ToWireBagPosition(operation.position)
            : operation.position));
    switch (operation.type) {
      case InventoryOperationType::kAdd:
      case InventoryOperationType::kBagNewItem:
        if (const game::item::ItemSlot* item =
                character.GetItem(operation.tab, operation.position)) {
          game::item::Encode(packet, *item);
        } else {
          util::LogError("[Inventory] LP 42 add at {}/{} has no item",
                         static_cast<int>(std::to_underlying(operation.tab)),
                         operation.position);
        }
        break;
      case InventoryOperationType::kUpdateQuantity:
      case InventoryOperationType::kUpdateBagQuantity:
      case InventoryOperationType::kMove:
        packet.Encode2(static_cast<uint16_t>(operation.value));
        break;
      case InventoryOperationType::kBagToBag:
        packet.Encode2(static_cast<uint16_t>(game::inventory::ToWireBagPosition(
            static_cast<int16_t>(operation.value))));
        break;
      case InventoryOperationType::kItemExp:
        packet.Encode8(static_cast<uint64_t>(operation.value));
        break;
      case InventoryOperationType::kUpdateBagPos:
        packet.Encode4(static_cast<uint32_t>(game::inventory::ToWireBagPosition(
            static_cast<int16_t>(operation.value))));
        break;
      case InventoryOperationType::kRemove:
      case InventoryOperationType::kBagRemove:
      case InventoryOperationType::kBagRemoveSlot:
        break;
    }
  }
  if (change.touches_equipped()) {
    packet.Encode1(kUnknownSecondaryStatChangedPoint);
  }
  return packet;
}

OutPacket InventoryGrow(const game::inventory::InventoryType tab,
                        const uint8_t slot_count) {
  OutPacket packet(opcode::Server::kInventoryGrow);
  packet.Encode1(static_cast<uint8_t>(std::to_underlying(tab)));
  packet.Encode1(slot_count);
  return packet;
}

OutPacket GatherItemResult(const game::inventory::InventoryType tab) {
  OutPacket packet(opcode::Server::kGatherItemResult);
  packet.Encode1(kUnknownArrangeItemResultByte);
  packet.Encode1(static_cast<uint8_t>(std::to_underlying(tab)));
  return packet;
}

OutPacket SortItemResult(const game::inventory::InventoryType tab) {
  OutPacket packet(opcode::Server::kSortItemResult);
  packet.Encode1(kUnknownArrangeItemResultByte);
  packet.Encode1(static_cast<uint8_t>(std::to_underlying(tab)));
  return packet;
}

OutPacket CharSlotIncResultPacket(const CharSlotIncResult result) {
  // OnCharSlotIncResult 0x16D98B0 u8: nonzero hides the result notice
  constexpr uint8_t kShowCharSlotIncNotice = 0;
  OutPacket packet(opcode::Server::kCharSlotIncResult);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(result)));
  packet.Encode1(kShowCharSlotIncNotice);
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
