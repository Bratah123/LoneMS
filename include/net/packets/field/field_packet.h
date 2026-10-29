#ifndef LONEMS_NET_PACKETS_FIELD_FIELD_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_FIELD_PACKET_H_

#include <cstdint>

#include "game/field/quick_move.h"
#include "net/packet.h"

namespace lonems::net::packets::field {

// CField::OnChangeMobZone 0x78B180: the zone a zone mob shows (0 none)
[[nodiscard]] OutPacket ChangeMobZone(uint32_t mob_id, int32_t zone);

// CField::OnSetQuickMoveInfo 0x7A8B10. An empty list hides the button
[[nodiscard]] OutPacket SetQuickMoveInfo(
    const game::field::QuickMoveList& list);

// CField::OnTransferFieldReqIgnored 0x7AD890 codes, named from their text
enum class TransferFieldReqIgnoredCode : uint8_t {
  kPortalClosed = 1,
  kCannotGoThere = 2,
};

// Unlocks exclusive requests and shows the code's message
[[nodiscard]] OutPacket TransferFieldReqIgnored(
    TransferFieldReqIgnoredCode code);

// CField::OnTransferChannelReqIgnored 0x7ADC80 codes, named from their text
enum class TransferChannelReqIgnoredCode : uint8_t {
  kCannotMoveToChannel = 1,
  kCannotEnterCashShop = 2,
  kCannotEnterMonsterLife = 3,
  kPvEServerOnly = 4,
  kCashShopRestricted = 5,
  kCannotDoItNow = 6,
  kPlayerNotFound = 7,
  kCannotMoveToChannel8 = 8,
  kItcUnavailable = 9,
  kItcUserCountLimit = 10,
  kItcLevelLimit = 11,
};

// Unlocks exclusive requests and shows the code's message
[[nodiscard]] OutPacket TransferChannelReqIgnored(
    TransferChannelReqIgnoredCode code);

}  // namespace lonems::net::packets::field

#endif  // LONEMS_NET_PACKETS_FIELD_FIELD_PACKET_H_
