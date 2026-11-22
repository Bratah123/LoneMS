#include <chrono>
#include <cstdint>
#include <limits>
#include <string_view>
#include <utility>

#include "game/inventory/inventory.h"
#include "game/item/zero_weapon.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/inventory/user_item_use.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

using game::inventory::InventoryType;

// CUIEgoEquip::OnButtonClicked 0xE988C0 button 2005: Lazuli talks
constexpr std::string_view kZeroWeaponTalkScript = "zeroWeaponTalk";
constexpr int32_t kLazuliNpcId = 2'400'010;
// DropItemOnUpgradeBox 0xE9AAE0 sends the equip tab and -10 after the item
constexpr uint32_t kEgoEquipTargetTab =
    std::to_underlying(InventoryType::kEquip);
// The window's item list index, a row of a 128-slot tab and its scroll
constexpr uint32_t kMaxEgoEquipVisibleIndex = 256;

}  // namespace

// CUIEgoEquip::Update 0xE98D60, empty, not exclusive. LP 1199
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kEgoEquipGaugeCompleteReturn) {
  client.item_upgrade().OnEgoEquipGaugeComplete(
      std::chrono::steady_clock::now());
}

// CUIEgoEquip::OnCreateUpgradeItemCostInfo 0xE97530 after the dialog
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kEgoEquipCreateUpgradeItem) {
  const uint32_t index = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    util::LogDebug("[Item] {} CP 537 malformed", client.character_id());
    return;
  }
  client.item_upgrade().OnEgoEquipCreateUpgradeItem(
      index, std::chrono::steady_clock::now());
}

// CUIEgoEquip::SendUpgradeItemCostRequest 0xE94250: u32 index, u8 confirm
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kEgoEquipCreateUpgradeItemCostRequest) {
  const uint32_t index = packet.Decode4();
  const uint8_t confirm = packet.Decode1();
  if (packet.failed() || packet.remaining() != 0 || confirm > 1) {
    util::LogDebug("[Item] {} CP 538 malformed", client.character_id());
    return;
  }
  client.item_upgrade().OnEgoEquipCostRequest(index, confirm != 0);
}

// CUIEgoEquip::OnButtonClicked 0xE988C0 button 2005, empty: the tier talk
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kEgoEquipTalkRequest) {
  if (const auto refused =
          game::item::CheckZeroWeaponWindow(client.character_data())) {
    util::LogDebug("[Item] {} CP 539 refused: {}", client.character_id(),
                   *refused);
    return;
  }
  if (!RunNamedNpcScript(server, client, kZeroWeaponTalkScript, kLazuliNpcId)) {
    util::LogDebug("[Item] {} CP 539: the weapon talk did not start",
                   client.character_id());
  }
}

// CUIEgoEquip::DropItemOnUpgradeBox 0xE9AAE0: tab, pos, 1, -10, index
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kEgoEquipCheckUpdateItemRequest) {
  const uint32_t tab = packet.Decode4();
  const auto position = static_cast<int32_t>(packet.Decode4());
  const uint32_t equip_tab = packet.Decode4();
  const auto equip_position = static_cast<int32_t>(packet.Decode4());
  const uint32_t visible_index = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0 ||
      equip_tab != kEgoEquipTargetTab ||
      equip_position != game::item::kZeroLapisPosition || position <= 0 ||
      position > std::numeric_limits<int16_t>::max() ||
      tab > std::to_underlying(InventoryType::kCash) ||
      visible_index >= kMaxEgoEquipVisibleIndex) {
    util::LogDebug("[Item] {} CP 540 malformed", client.character_id());
    return;
  }
  client.item_upgrade().OnEgoEquipCheckUpgradeItem(
      static_cast<InventoryType>(tab), static_cast<int16_t>(position),
      visible_index);
}

// CUIEgoEquip::SendLuckyItemRequest 0xE94180, exclusive: tick, slot, -10
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserLuckyItemUseRequest) {
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto equip_position = static_cast<int16_t>(packet.Decode2());
  const auto now = std::chrono::steady_clock::now();
  if (packet.failed() || packet.remaining() != 0) {
    util::LogDebug("[Item] {} CP 313 malformed", client.character_id());
    client.item_use().OnLuckyItemUseRequest(0, 0, now);
    return;
  }
  client.item_use().OnLuckyItemUseRequest(position, equip_position, now);
}

}  // namespace lonems::server
