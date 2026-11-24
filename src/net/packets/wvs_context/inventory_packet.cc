#include "net/packets/wvs_context/inventory_packet.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>

#include "game/character/character_data.h"
#include "game/inventory/bag.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item_slot.h"
#include "net/client_socket.h"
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

OutPacket InventoryOperationHeader(const uint8_t count,
                                   const bool excl_request_sent) {
  OutPacket packet(opcode::Server::kInventoryOperation);
  packet.Encode1(excl_request_sent ? 1 : 0);
  packet.Encode1(count);
  packet.Encode1(kUnknownInventoryOperationFlag);
  return packet;
}

void EncodeInventoryEntry(OutPacket& packet,
                          const game::inventory::InventoryOperation& operation,
                          const game::character::CharacterData& character) {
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

void SendPickupEntries(ClientSocket& socket, const uint8_t count,
                       const std::span<const uint8_t> entries) {
  OutPacket packet = InventoryOperationHeader(count, false);
  packet.EncodeBuffer(entries);
  socket.SendPacket(packet);
}

}  // namespace

OutPacket InventoryOperation(const game::inventory::InventoryChange& change,
                             const game::character::CharacterData& character,
                             const bool excl_request_sent) {
  OutPacket packet = InventoryOperationHeader(
      static_cast<uint8_t>(change.operations().size()), excl_request_sent);
  for (const auto& operation : change.operations()) {
    EncodeInventoryEntry(packet, operation, character);
  }
  if (change.touches_equipped()) {
    packet.Encode1(kUnknownSecondaryStatChangedPoint);
  }
  return packet;
}

void InventoryPickupBatch::Append(
    ClientSocket& socket, const game::inventory::InventoryChange& change,
    const game::character::CharacterData& character) {
  if (change.touches_equipped()) {
    Flush(socket);
    socket.SendPacket(InventoryOperation(change, character, false));
    return;
  }
  constexpr size_t kHeaderSize = sizeof(uint16_t) + 3 * sizeof(uint8_t);
  for (const auto& operation : change.operations()) {
    if (count_ == std::numeric_limits<uint8_t>::max()) {
      Flush(socket);
    }
    if (!entries_) {
      entries_.emplace();
    }
    const size_t before = entries_->size();
    EncodeInventoryEntry(*entries_, operation, character);
    if (entries_->size() > kMaxSendPacketSize - kHeaderSize) {
      const auto encoded = entries_->data();
      SendPickupEntries(socket, count_, encoded.first(before));
      OutPacket next;
      next.EncodeBuffer(encoded.subspan(before));
      entries_ = std::move(next);
      count_ = 0;
    }
    ++count_;
  }
}

void InventoryPickupBatch::Flush(ClientSocket& socket) {
  if (entries_) {
    SendPickupEntries(socket, count_, entries_->data());
    entries_.reset();
    count_ = 0;
  }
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
