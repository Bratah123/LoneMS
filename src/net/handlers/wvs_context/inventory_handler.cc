#include <chrono>
#include <cstdint>
#include <optional>
#include <utility>

#include "game/inventory/bag.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item_slot.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/channel/user_drop.h"
#include "user/inventory/user_inventory.h"
#include "user/user.h"

namespace lonems::server {

// CUIBitsInventory::CanPutItemIntoSlot 0x13FC990
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSetBitsCase) {
  static_cast<void>(packet.Decode4());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  if (!packet.failed()) {
    static_cast<void>(client.inventory().SetBitsCase(item_id));
  }
}

// CWvsContext::SendChangeSlotPositionRequest 0x16A3360: tab, from, to, count
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserChangeSlotPositionRequest) {
  static_cast<void>(packet.Decode4());
  game::inventory::ChangeSlotPositionRequest request{
      .tab = static_cast<game::inventory::InventoryType>(packet.Decode1()),
      .from = static_cast<int16_t>(packet.Decode2()),
      .to = static_cast<int16_t>(packet.Decode2()),
      .count = static_cast<int16_t>(packet.Decode2())};
  if (packet.failed()) {
    request = {};
  }
  const auto now = std::chrono::steady_clock::now();
  if (request.to == 0 && request.from != 0) {
    if (std::optional<game::item::ItemSlot> item =
            client.inventory().TakeItemToDrop(request, now)) {
      DropAfterSave(server, client, std::move(item), 0);
    }
    return;
  }
  client.inventory().OnChangeSlotPositionRequest(request, now);
}

// CWvsContext::SendGatherItemRequest 0x1678430: update time, tab
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserGatherItemRequest) {
  static_cast<void>(packet.Decode4());
  auto tab = static_cast<game::inventory::InventoryType>(packet.Decode1());
  if (packet.failed()) {
    tab = game::inventory::InventoryType::kHeld;
  }
  client.inventory().OnArrangeItemRequest(
      tab, game::inventory::ArrangeOrder::kGather,
      std::chrono::steady_clock::now());
}

// CWvsContext::SendSortItemRequest 0x1678500: update time, tab
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSortItemRequest) {
  static_cast<void>(packet.Decode4());
  auto tab = static_cast<game::inventory::InventoryType>(packet.Decode1());
  if (packet.failed()) {
    tab = game::inventory::InventoryType::kHeld;
  }
  client.inventory().OnArrangeItemRequest(tab,
                                          game::inventory::ArrangeOrder::kSort,
                                          std::chrono::steady_clock::now());
}

// CWvsContext::SendBagItemRequest 0x16A3A80: update time, slot, item id, tab
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserBagItemUseRequest) {
  static_cast<void>(packet.Decode4());
  auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  auto tab = static_cast<game::inventory::InventoryType>(packet.Decode1());
  if (packet.failed()) {
    position = 0;
    tab = game::inventory::InventoryType::kHeld;
  }
  client.inventory().OnBagItemUseRequest(tab, position, item_id,
                                         std::chrono::steady_clock::now());
}

// SendPopOrPushBagItemToInven 0x16785D0: mode, tab, then the mode's positions
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserPopOrPushBagItemToInven) {
  using game::inventory::PopOrPushBagMode;
  static_cast<void>(packet.Decode4());
  const auto mode = static_cast<PopOrPushBagMode>(packet.Decode4());
  auto tab = static_cast<game::inventory::InventoryType>(packet.Decode1());
  const int32_t bag_position = mode != PopOrPushBagMode::kPushToEmptyBagSlot
                                   ? static_cast<int32_t>(packet.Decode4())
                                   : 0;
  const int16_t position = mode != PopOrPushBagMode::kPopToEmptySlot
                               ? static_cast<int16_t>(packet.Decode2())
                               : int16_t{0};
  if (packet.failed()) {
    tab = game::inventory::InventoryType::kHeld;
  }
  client.inventory().OnPopOrPushBagItemRequest(
      mode, tab, bag_position, position, std::chrono::steady_clock::now());
}

// CWvsContext::SendBagToBagItem 0x16786D0: from, to, u32 tab
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserBagToBagItem) {
  static_cast<void>(packet.Decode4());
  const auto from = static_cast<int32_t>(packet.Decode4());
  const auto to = static_cast<int32_t>(packet.Decode4());
  auto tab = static_cast<game::inventory::InventoryType>(packet.Decode4());
  if (packet.failed()) {
    tab = game::inventory::InventoryType::kHeld;
  }
  client.inventory().OnBagToBagItemRequest(tab, from, to,
                                           std::chrono::steady_clock::now());
}

// CWvsContext::SendPourInBagToBag 0x16787B0: receive bag, send bag, u32 tab
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserPourInBagToBag) {
  static_cast<void>(packet.Decode4());
  const auto receive = static_cast<int32_t>(packet.Decode4());
  const auto send = static_cast<int32_t>(packet.Decode4());
  auto tab = static_cast<game::inventory::InventoryType>(packet.Decode4());
  if (packet.failed()) {
    tab = game::inventory::InventoryType::kHeld;
  }
  client.inventory().OnPourInBagToBagRequest(tab, receive, send,
                                             std::chrono::steady_clock::now());
}

}  // namespace lonems::server
