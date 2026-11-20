#ifndef LONEMS_NET_PACKETS_FIELD_DEFENSE_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_DEFENSE_PACKET_H_

#include <cstdint>

#include "net/packet.h"

namespace lonems::net::packets::field {

// CField_Defense::OnResult 0x7E8500: one member's result window
struct DefenseResultRow {
  bool cleared = false;
  // Rows 1-3 have no label in the client, this order is a reading
  uint32_t waves_cleared = 0;
  uint32_t life = 0;
  uint32_t kills = 0;
  uint32_t exp = 0;
};

// CField_Defense::OnSetWave 0x7E78E0
[[nodiscard]] OutPacket DefenseWave(uint32_t wave);
// CField_Defense::OnSetLife 0x7E7900
[[nodiscard]] OutPacket DefenseLife(uint32_t life);
// CField_Defense::OnSetPoint 0x7E7920
[[nodiscard]] OutPacket DefensePoint(uint32_t points);
[[nodiscard]] OutPacket DefenseResult(const DefenseResultRow& row);

}  // namespace lonems::net::packets::field

#endif  // LONEMS_NET_PACKETS_FIELD_DEFENSE_PACKET_H_
