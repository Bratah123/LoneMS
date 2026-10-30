#ifndef LONEMS_NET_PACKETS_FIELD_FIELD_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_FIELD_PACKET_H_

#include <cstdint>
#include <string_view>

#include "game/field/quick_move/quick_move.h"
#include "net/packet.h"

namespace lonems::net::packets::field {

// CField::OnGroupMessage nType, the same value CP 316 sends
enum class GroupMessageType : uint8_t {
  kGuild = 2,
  kAlliance = 3,
};

// CField::OnGroupMessage 0x7B2080 (LP 375)
[[nodiscard]] OutPacket GroupMessage(GroupMessageType type,
                                     std::string_view name,
                                     std::string_view text);

// CField::OnChatLetClientConnect 0x788790 connects the chat socket only when
// the id is CWvsContext+8724, the local character
[[nodiscard]] OutPacket ChatLetClientConnect(uint32_t character_id);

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

// CField::OnClock 0x797360 u8 clock type
enum class ClockType : uint8_t {
  // u32 seconds left, CClock at CField+1008 counts down from it
  kCountdown = 2,
};

// LP 389 with a countdown. A negative value is skipped by the client
[[nodiscard]] OutPacket Clock(int32_t seconds);
// CField::OnDestroyClock 0x782540 (LP 396)
[[nodiscard]] OutPacket DestroyClock();

// LP 1059 / 1018 u8: which StringPool line the client prints
enum class ClosingNoticeKind : uint8_t {
  // StringPool 4992 / 4995: closes unless the boss is summoned in time
  kUntilSummon = 0,
  // StringPool 4993 / 4996: closes in the given minutes
  kUntilClose = 1,
};

// CField::OnZakumTimer 0x7AE4D0: u8 kind, i32 minutes (0 prints closed)
[[nodiscard]] OutPacket ZakumTimer(ClosingNoticeKind kind, int32_t minutes);
// 0x7B1380, OnZakumTimer's layout with the Horntail's Cave lines
[[nodiscard]] OutPacket HorntailCaveClosureNotice(ClosingNoticeKind kind,
                                                  int32_t minutes);

}  // namespace lonems::net::packets::field

#endif  // LONEMS_NET_PACKETS_FIELD_FIELD_PACKET_H_
