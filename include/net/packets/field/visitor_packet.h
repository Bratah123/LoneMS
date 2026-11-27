#ifndef LONEMS_NET_PACKETS_FIELD_VISITOR_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_VISITOR_PACKET_H_

#include <cstdint>

#include "net/packet.h"

namespace lonems::net::packets::field {

// CField::OnVisitorStageViewer 0x788B20 mode
enum class VisitorBoard : uint32_t {
  kRankBoard = 1,
  kResultBoard = 2,
};

// CField::OnVisitorStageViewer 0x788B20: opens the board or repaints it
[[nodiscard]] OutPacket VisitorStageViewer(VisitorBoard board);
// CUIVisitorRankBoard_OnUpdatePackedValue 0x13FE130: low word left, high right
[[nodiscard]] OutPacket VisitorRankBoardUpdate(uint16_t kills, uint16_t goal);

}  // namespace lonems::net::packets::field

#endif  // LONEMS_NET_PACKETS_FIELD_VISITOR_PACKET_H_
