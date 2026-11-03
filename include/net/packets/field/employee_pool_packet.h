#ifndef LONEMS_NET_PACKETS_FIELD_EMPLOYEE_POOL_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_EMPLOYEE_POOL_PACKET_H_

#include <cstdint>

#include "game/field/pool/employee_pool.h"
#include "game/mini_room/mini_room.h"
#include "net/packet.h"

namespace lonems::net::packets::employee_pool {

// LP 837, CEmployeePool::OnEmployeeEnterField 0x6FFA30
[[nodiscard]] OutPacket EmployeeEnterField(
    const game::field::Employee& employee,
    const game::mini_room::MiniRoom* room);
// LP 838, CEmployeePool::OnEmployeeLeaveField 0x6FF8B0
[[nodiscard]] OutPacket EmployeeLeaveField(uint32_t employer_id);
// LP 839, CEmployeePool::OnEmployeeMiniRoomBalloon 0x6FF350
[[nodiscard]] OutPacket EmployeeMiniRoomBalloon(
    uint32_t employer_id, const game::mini_room::MiniRoom* room);

}  // namespace lonems::net::packets::employee_pool

#endif  // LONEMS_NET_PACKETS_FIELD_EMPLOYEE_POOL_PACKET_H_
