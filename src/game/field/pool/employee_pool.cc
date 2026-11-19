#include "game/field/pool/employee_pool.h"

#include <algorithm>
#include <cstdint>
#include <utility>

#include "game/field/pool/mini_room_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/mini_room/mini_room.h"
#include "net/packets/field/employee_pool_packet.h"
#include "user/user.h"

namespace lonems::game::field {

void EmployeePool::Spawn(Employee employee, const mini_room::MiniRoom* room,
                         const UserPool& users) {
  Remove(employee.employer_id, users);
  users.Broadcast(
      net::packets::employee_pool::EmployeeEnterField(employee, room));
  employees_.push_back(std::move(employee));
}

bool EmployeePool::Remove(const uint32_t employer_id, const UserPool& users) {
  const auto removed =
      std::erase_if(employees_, [employer_id](const Employee& employee) {
        return employee.employer_id == employer_id;
      });
  if (removed == 0) {
    return false;
  }
  users.Broadcast(net::packets::employee_pool::EmployeeLeaveField(employer_id));
  return true;
}

void EmployeePool::UpdateBalloon(const uint32_t employer_id,
                                 const mini_room::MiniRoom* room,
                                 const UserPool& users) const {
  if (Find(employer_id) == nullptr) {
    return;
  }
  users.Broadcast(
      net::packets::employee_pool::EmployeeMiniRoomBalloon(employer_id, room));
}

const Employee* EmployeePool::Find(const uint32_t employer_id) const {
  const auto found =
      std::ranges::find(employees_, employer_id, &Employee::employer_id);
  return found != employees_.end() ? &*found : nullptr;
}

void EmployeePool::SendEnterField(const user::User& user,
                                  const mini_room::MiniRoomPool& rooms) const {
  for (const Employee& employee : employees_) {
    user.socket().SendPacket(net::packets::employee_pool::EmployeeEnterField(
        employee, rooms.Find(employee.room_sn)));
  }
}

}  // namespace lonems::game::field
