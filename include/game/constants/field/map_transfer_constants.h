#ifndef LONEMS_GAME_CONSTANTS_FIELD_MAP_TRANSFER_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_FIELD_MAP_TRANSFER_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>

namespace lonems::game::constants {

// get_maptransfer_item_type 0x10878F0 returns list 5 for this item
inline constexpr int32_t kHyperTeleportRockItemId = 5040004;
// CUIMapTransfer::UpdateFieldList 0x1087C7A: 999999999 is an empty slot
inline constexpr uint32_t kEmptyMapTransfer = 999999999;
// adwMapTransfer[5], Ex[10], Premium[13] and Hyper Teleport Rock [13]
inline constexpr std::array<uint8_t, 4> kMapTransferSizes = {5, 10, 13, 13};
inline constexpr auto kMapTransferListCount =
    static_cast<uint8_t>(kMapTransferSizes.size());
// The record list of the Hyper Teleport Rock
inline constexpr uint8_t kHyperTeleportRockList = 3;
// LP 61 mode 11, StringPool 3679
inline constexpr uint8_t kMapTransferMinLevel = 7;
// RunMapTransferItem 0x16B43E6 refuses to leave a field with these CField+860
inline constexpr int32_t kMapTransferLimitedFieldOptions = 0x42;
inline constexpr std::chrono::milliseconds kMapTransferRequestInterval{500};

// CWvsContext::SendPortalScrollUseRequest 0x16DE630: CanSendExclRequest(500)
inline constexpr std::chrono::milliseconds kPortalScrollUseInterval{500};
// 0x16DE630 refuses every portal scroll on this CField+860 bit (StringPool 320)
inline constexpr int32_t kFieldOptPortalScrollLimit = 0x20;
// 0x16DE630 refuses a scroll with its own moveTo on this CField+860 bit
inline constexpr int32_t kFieldOptSpecificPortalScrollLimit = 0x100;
// 0x16DE630 Spec moveTo default (StringPool 2888): the field's returnMap
inline constexpr int32_t kPortalScrollReturnMap = 999999999;
// Bounds CWvsContext::IsConnected (not traced): one continent per 10^8 ids
inline constexpr int32_t kContinentFieldDivisor = 100000000;

// set_maptransfer_value 0x10879A0 maps the client's type to a record list
[[nodiscard]] constexpr std::optional<uint8_t> MapTransferList(
    const uint8_t client_type) {
  switch (client_type) {
    case 1:
      return uint8_t{0};
    case 2:
      return uint8_t{1};
    case 3:
      return uint8_t{2};
    case 5:
      return kHyperTeleportRockList;
    default:
      return std::nullopt;
  }
}

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_FIELD_MAP_TRANSFER_CONSTANTS_H_
