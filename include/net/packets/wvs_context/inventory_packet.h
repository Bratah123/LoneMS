#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_INVENTORY_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_INVENTORY_PACKET_H_

#include <cstdint>
#include <optional>

#include "game/character/character_data.h"
#include "game/inventory/inventory_change.h"
#include "net/packet.h"

namespace lonems::net {
class ClientSocket;
}

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnInventoryOperation 0x1708820, built after Apply
[[nodiscard]] OutPacket InventoryOperation(
    const game::inventory::InventoryChange& change,
    const game::character::CharacterData& character, bool excl_request_sent);

class InventoryPickupBatch {
 public:
  void Append(ClientSocket& socket,
              const game::inventory::InventoryChange& change,
              const game::character::CharacterData& character);
  void Flush(ClientSocket& socket);

 private:
  std::optional<OutPacket> entries_;
  uint8_t count_ = 0;
};

// CWvsContext::OnInventoryGrow 0x16DD6E0 resizes the tab and redraws CUIItem
[[nodiscard]] OutPacket InventoryGrow(game::inventory::InventoryType tab,
                                      uint8_t slot_count);

// CWvsContext::OnGatherItemResult 0x16CF1F0 -> SetArrangeButton(tab, 1)
[[nodiscard]] OutPacket GatherItemResult(game::inventory::InventoryType tab);

// CWvsContext::OnSortItemResult 0x16CF220 -> SetArrangeButton(tab, 0)
[[nodiscard]] OutPacket SortItemResult(game::inventory::InventoryType tab);

// CWvsContext::OnCharSlotIncResult 0x16D98B0 u32 result
enum class CharSlotIncResult : int32_t {
  // StringPool 9263
  kAlreadyExpanded = -1,
  // StringPool 9264
  kFailed = 0,
  // StringPool 9267, and the client adds one to CWvsContext+8708
  kSuccess = 1,
};

[[nodiscard]] OutPacket CharSlotIncResultPacket(CharSlotIncResult result);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_INVENTORY_PACKET_H_
