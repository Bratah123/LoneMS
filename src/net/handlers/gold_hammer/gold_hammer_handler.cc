#include <chrono>
#include <cstdint>
#include <limits>
#include <utility>

#include "game/inventory/inventory.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

[[nodiscard]] bool FitsPosition(const int32_t value) {
  return value >= std::numeric_limits<int16_t>::min() &&
         value <= std::numeric_limits<int16_t>::max();
}

}  // namespace

// CUIGoldHammer button 0xF91810, exclusive. Answered by LP 1196
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGoldHammerRequest) {
  static_cast<void>(packet.Decode4());
  const auto hammer_position = static_cast<int32_t>(packet.Decode4());
  const auto hammer_id = static_cast<int32_t>(packet.Decode4());
  const auto equip_tab = static_cast<int32_t>(packet.Decode4());
  const auto equip_position = static_cast<int32_t>(packet.Decode4());
  const bool valid =
      !packet.failed() && FitsPosition(hammer_position) &&
      FitsPosition(equip_position) &&
      std::cmp_equal(equip_tab, std::to_underlying(
                                    game::inventory::InventoryType::kEquip));
  client.item_upgrade().OnGoldHammerRequest(
      valid ? static_cast<int16_t>(hammer_position) : int16_t{0}, hammer_id,
      valid ? static_cast<int16_t>(equip_position) : int16_t{0},
      std::chrono::steady_clock::now());
}

// CUIGoldHammer::Update 0xF91810 after the gauge: u32 mode, u32 result
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGoldHammerComplete) {
  client.item_upgrade().OnGoldHammerComplete();
}

// CUIViciousHammer::Update 0xF919F0 after the gauge, the same shape as CP 848
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kViciousHammerComplete) {
  client.item_upgrade().OnViciousHammerComplete();
}

}  // namespace lonems::server
