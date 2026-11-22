#include <chrono>
#include <cstdint>
#include <string_view>

#include "game/item/item_upgrade.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/user.h"

namespace lonems::server {

namespace {

// u32 tick, u16 scroll slot, u16 equip position
game::item::UpgradeItemUseRequest DecodeUpgradeItemUse(net::InPacket& packet) {
  static_cast<void>(packet.Decode4());
  game::item::UpgradeItemUseRequest request;
  request.scroll_position = static_cast<int16_t>(packet.Decode2());
  request.equip_position = static_cast<int16_t>(packet.Decode2());
  return request;
}

// CP 204 to 210 families the server does not roll yet: u8 enchant last
void RefuseUnbuiltFamily(user::User& client, net::InPacket& packet,
                         const std::string_view family) {
  game::item::UpgradeItemUseRequest request = DecodeUpgradeItemUse(packet);
  request.enchant_dlg = packet.Decode1() != 0;
  if (packet.failed()) {
    request = {};
  }
  client.item_upgrade().RefuseUpgradeItemUse(request, family);
}

// CP 207 and CP 208: u8 enchant last
void UseItemOptionUpgradeItem(user::User& client, net::InPacket& packet,
                              const bool additional) {
  game::item::UpgradeItemUseRequest request = DecodeUpgradeItemUse(packet);
  request.enchant_dlg = packet.Decode1() != 0;
  if (packet.failed()) {
    client.item_upgrade().RefuseUpgradeItemUse({}, "truncated");
    return;
  }
  const game::inventory::InventoryItem* slot =
      client.character_data()
          .inventory(game::inventory::InventoryType::kConsume)
          .Find(request.scroll_position);
  request.scroll_id =
      slot != nullptr ? game::item::Base(slot->item).item_id : 0;
  client.item_upgrade().OnItemOptionUpgradeItemUseRequest(
      request, additional, std::chrono::steady_clock::now());
}

}  // namespace

// CWvsContext::SendUpgradeItemUseRequest 0x1679270, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserUpgradeItemUseRequest) {
  game::item::UpgradeItemUseRequest request = DecodeUpgradeItemUse(packet);
  request.enchant_extra = packet.Decode2() != 0;
  request.enchant_dlg = packet.Decode1() != 0;
  if (packet.failed()) {
    client.item_upgrade().RefuseUpgradeItemUse({}, "truncated");
    return;
  }
  const game::inventory::InventoryItem* slot =
      client.character_data()
          .inventory(game::inventory::InventoryType::kConsume)
          .Find(request.scroll_position);
  request.scroll_id =
      slot != nullptr ? game::item::Base(slot->item).item_id : 0;
  client.item_upgrade().OnUpgradeItemUseRequest(
      request, std::chrono::steady_clock::now());
}

// CWvsContext::SendUpgradeAssistItemUseRequest 0x1679380, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserUpgradeAssistItemUseRequest) {
  game::item::UpgradeItemUseRequest request = DecodeUpgradeItemUse(packet);
  request.enchant_dlg = packet.Decode1() != 0;
  if (packet.failed()) {
    client.inventory().ApplyInventoryChange({}, true);
    return;
  }
  const game::inventory::InventoryItem* slot =
      client.character_data()
          .inventory(game::inventory::InventoryType::kConsume)
          .Find(request.scroll_position);
  request.scroll_id =
      slot != nullptr ? game::item::Base(slot->item).item_id : 0;
  client.item_upgrade().OnUpgradeAssistItemUseRequest(
      request, false, std::chrono::steady_clock::now());
}

// CWvsContext::SendHyperUpgradeItemUseRequest 0x1678FA0, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserHyperUpgradeItemUseRequest) {
  game::item::UpgradeItemUseRequest request = DecodeUpgradeItemUse(packet);
  request.enchant_dlg = packet.Decode1() != 0;
  static_cast<void>(packet.Decode1());
  if (packet.failed()) {
    client.item_upgrade().RefuseUpgradeItemUse({}, "truncated");
    return;
  }
  const game::inventory::InventoryItem* slot =
      client.character_data()
          .inventory(game::inventory::InventoryType::kConsume)
          .Find(request.scroll_position);
  request.scroll_id =
      slot != nullptr ? game::item::Base(slot->item).item_id : 0;
  client.item_upgrade().OnHyperUpgradeItemUseRequest(
      request, std::chrono::steady_clock::now());
}

// CWvsContext::SendExItemUpgradeItemUseRequest 0x16790B0, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserExItemUpgradeItemUseRequest) {
  game::item::UpgradeItemUseRequest request = DecodeUpgradeItemUse(packet);
  request.enchant_dlg = packet.Decode1() != 0;
  if (packet.failed()) {
    client.item_upgrade().RefuseUpgradeItemUse({}, "truncated");
    return;
  }
  const game::inventory::InventoryItem* slot =
      client.character_data()
          .inventory(game::inventory::InventoryType::kConsume)
          .Find(request.scroll_position);
  request.scroll_id =
      slot != nullptr ? game::item::Base(slot->item).item_id : 0;
  client.item_upgrade().OnExItemUpgradeItemUseRequest(
      request, std::chrono::steady_clock::now());
}

// CWvsContext::SendEventUpgradeItemUseRequest 0x1678EA0, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserEventUpgradeItemUseRequest) {
  RefuseUnbuiltFamily(client, packet, "event scrolls are not built");
}

// CWvsContext::SendItemOptionUpgradeItemUseRequest 0x1678AF0, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserItemOptionUpgradeItemUseRequest) {
  UseItemOptionUpgradeItem(client, packet, false);
}

// CWvsContext::SendAdditionalOptUpgradeItemUseRequest 0x167AF70, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserAdditionalOptUpgradeItemUseRequest) {
  UseItemOptionUpgradeItem(client, packet, true);
}

}  // namespace lonems::server
