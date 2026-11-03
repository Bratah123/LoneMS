#ifndef LONEMS_GAME_FIELD_POOL_EMPLOYEE_POOL_H_
#define LONEMS_GAME_FIELD_POOL_EMPLOYEE_POOL_H_

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::mini_room {
class MiniRoom;
class MiniRoomPool;
}  // namespace lonems::game::mini_room

namespace lonems::game::field {

// A Hired Merchant standing in the field (CEmployee), keyed by its employer
struct Employee {
  uint32_t employer_id = 0;
  int32_t template_id = 0;
  int16_t x = 0;
  int16_t y = 0;
  int16_t foothold = 0;
  std::string name;
  ObjectId room_sn = 0;
};

// Client CEmployeePool
class EmployeePool {
 public:
  // LP 837 to the field
  void Spawn(Employee employee, const mini_room::MiniRoom* room,
             const UserPool& users);
  // LP 838. False when the employer has none here
  bool Remove(uint32_t employer_id, const UserPool& users);
  // LP 839 after the room's title or visitors changed
  void UpdateBalloon(uint32_t employer_id, const mini_room::MiniRoom* room,
                     const UserPool& users) const;

  [[nodiscard]] const Employee* Find(uint32_t employer_id) const;
  [[nodiscard]] std::span<const Employee> employees() const {
    return employees_;
  }
  [[nodiscard]] bool empty() const { return employees_.empty(); }

  // LP 837 per Employee to a user entering
  void SendEnterField(const user::User& user,
                      const mini_room::MiniRoomPool& rooms) const;

 private:
  std::vector<Employee> employees_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_EMPLOYEE_POOL_H_
