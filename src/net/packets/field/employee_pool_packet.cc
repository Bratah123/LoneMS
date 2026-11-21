#include "net/packets/field/employee_pool_packet.h"

#include <cstdint>

#include "game/constants/social/mini_room_constants.h"
#include "game/field/pool/employee_pool.h"
#include "game/mini_room/mini_room.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::employee_pool {

namespace {

// CEmployee::SetBalloon 0x6FEFA0 u8 type 0 destroys the balloon
constexpr uint8_t kNoBalloon = 0;

// CEmployee::SetBalloon 0x6FEFA0: type, sn, title, skin, visitors, max
void EncodeBalloon(OutPacket& packet, const game::mini_room::MiniRoom* room) {
  if (room == nullptr || !room->open()) {
    packet.Encode1(kNoBalloon);
    return;
  }
  packet.Encode1(static_cast<uint8_t>(room->type()));
  packet.Encode4(room->sn());
  packet.EncodeStr(room->title());
  packet.Encode1(room->spec());
  packet.Encode1(
      static_cast<uint8_t>(room->user_count() - (room->user(0) != 0 ? 1 : 0)));
  packet.Encode1(room->max_users());
}

}  // namespace

OutPacket EmployeeEnterField(const game::field::Employee& employee,
                             const game::mini_room::MiniRoom* room) {
  OutPacket packet(opcode::Server::kEmployeeEnterField);
  packet.Encode4(employee.employer_id);
  packet.Encode4(static_cast<uint32_t>(employee.template_id));
  packet.Encode2(static_cast<uint16_t>(employee.x));
  packet.Encode2(static_cast<uint16_t>(employee.y));
  packet.Encode2(static_cast<uint16_t>(employee.foothold));
  packet.EncodeStr(employee.name);
  EncodeBalloon(packet, room);
  return packet;
}

OutPacket EmployeeLeaveField(const uint32_t employer_id) {
  OutPacket packet(opcode::Server::kEmployeeLeaveField);
  packet.Encode4(employer_id);
  return packet;
}

OutPacket EmployeeMiniRoomBalloon(const uint32_t employer_id,
                                  const game::mini_room::MiniRoom* room) {
  OutPacket packet(opcode::Server::kEmployeeMiniRoomBalloon);
  packet.Encode4(employer_id);
  EncodeBalloon(packet, room);
  return packet;
}

}  // namespace lonems::net::packets::employee_pool
