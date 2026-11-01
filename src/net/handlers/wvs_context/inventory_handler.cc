#include <chrono>
#include <cstdint>
#include <optional>
#include <utility>

#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item_slot.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/channel/user_drop.h"
#include "user/user.h"

namespace lonems::server {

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
            client.TakeItemToDrop(request, now)) {
      DropAfterSave(server, client, std::move(item), 0);
    }
    return;
  }
  client.OnChangeSlotPositionRequest(request, now);
}

// CWvsContext::SendGatherItemRequest 0x1678430: update time, tab
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserGatherItemRequest) {
  static_cast<void>(packet.Decode4());
  auto tab = static_cast<game::inventory::InventoryType>(packet.Decode1());
  if (packet.failed()) {
    tab = game::inventory::InventoryType::kHeld;
  }
  client.OnArrangeItemRequest(tab, game::inventory::ArrangeOrder::kGather,
                              std::chrono::steady_clock::now());
}

// CWvsContext::SendSortItemRequest 0x1678500: update time, tab
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSortItemRequest) {
  static_cast<void>(packet.Decode4());
  auto tab = static_cast<game::inventory::InventoryType>(packet.Decode1());
  if (packet.failed()) {
    tab = game::inventory::InventoryType::kHeld;
  }
  client.OnArrangeItemRequest(tab, game::inventory::ArrangeOrder::kSort,
                              std::chrono::steady_clock::now());
}

}  // namespace lonems::server
