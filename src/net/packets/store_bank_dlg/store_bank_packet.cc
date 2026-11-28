#include "net/packets/store_bank_dlg/store_bank_packet.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

#include "game/constants/social/mini_room_constants.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/mini_room/shop/shop.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::store_bank_dlg {

namespace {

using game::constants::StoreBankResultType;

// CStoreBankDlg::SetItems 0xD3CC90 u8 -> CStoreBankDlg+220, meaning unknown
constexpr uint8_t kUnknownStoreBankByte220 = 0;
// CStoreBankDlg::SetItems 0xD3CC90 mask bit 2: a u64 money follows
constexpr uint64_t kStoreBankFlagMoney = 0x2;
// CStoreBankDlg::SetItems 0xD3CC90 mask bits 4-64: types 1-5, u8 count, items
constexpr std::array<uint64_t, 5> kStoreBankFlagTypes = {0x4, 0x8, 0x10, 0x20,
                                                         0x40};

[[nodiscard]] uint64_t ItemTypeFlags() {
  uint64_t flags = kStoreBankFlagMoney;
  for (const uint64_t flag : kStoreBankFlagTypes) {
    flags |= flag;
  }
  return flags;
}

OutPacket Result(const StoreBankResultType type) {
  OutPacket packet(opcode::Server::kStoreBankResult);
  packet.Encode1(std::to_underlying(type));
  return packet;
}

}  // namespace

OutPacket OpenStoreBankDlg(const int32_t npc_template_id,
                           const game::mini_room::EntrustedShop& shop) {
  OutPacket packet = Result(StoreBankResultType::kOpen);
  packet.Encode4(static_cast<uint32_t>(npc_template_id));
  packet.Encode1(kUnknownStoreBankByte220);
  packet.Encode8(ItemTypeFlags());
  packet.Encode8(static_cast<uint64_t>(shop.money));
  for (size_t index = 0; index < kStoreBankFlagTypes.size(); ++index) {
    const auto type = static_cast<game::inventory::InventoryType>(index + 1);
    uint8_t count = 0;
    for (const game::mini_room::EntrustedShopItem& item : shop.items) {
      count += item.bundles != 0 &&
                       game::item::GetInventoryType(
                           game::item::Base(item.item.item).item_id) == type
                   ? 1
                   : 0;
    }
    packet.Encode1(count);
    for (const game::mini_room::EntrustedShopItem& item : shop.items) {
      if (item.bundles != 0 &&
          game::item::GetInventoryType(
              game::item::Base(item.item.item).item_id) == type) {
        game::item::Encode(packet, item.item.item);
      }
    }
  }
  return packet;
}

OutPacket StoreBankFee(const int64_t days, const int64_t fee) {
  OutPacket packet = Result(StoreBankResultType::kCalculateFee);
  packet.Encode4(static_cast<uint32_t>(days));
  packet.Encode8(static_cast<uint64_t>(fee));
  return packet;
}

OutPacket StoreBankShopOpen(const int32_t npc_template_id,
                            const int32_t field_id, const uint8_t channel) {
  OutPacket packet = Result(StoreBankResultType::kShopOpen);
  packet.Encode4(static_cast<uint32_t>(npc_template_id));
  packet.Encode4(static_cast<uint32_t>(field_id));
  packet.Encode1(channel);
  return packet;
}

OutPacket StoreBankUnavailable() {
  return Result(StoreBankResultType::kUnavailable);
}

OutPacket StoreBankGetAllResult(
    const game::constants::StoreBankGetAllResult result) {
  OutPacket packet(opcode::Server::kStoreBankGetAllResult);
  packet.Encode1(std::to_underlying(result));
  return packet;
}

}  // namespace lonems::net::packets::store_bank_dlg
