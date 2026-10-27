#ifndef LONEMS_GAME_FIELD_POOL_USER_POOL_H_
#define LONEMS_GAME_FIELD_POOL_USER_POOL_H_

#include <cstdint>
#include <span>
#include <vector>

#include "net/packet.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {

// Client CUserPool. Users keep their character id as the object id
class UserPool {
 public:
  void Insert(user::User& user);
  void Erase(const user::User& user) noexcept;

  [[nodiscard]] user::User* Find(uint32_t character_id) const;
  [[nodiscard]] std::span<user::User* const> users() const { return users_; }
  [[nodiscard]] bool empty() const { return users_.empty(); }

  void Broadcast(const net::OutPacket& packet,
                 const user::User* except = nullptr) const;

 private:
  std::vector<user::User*> users_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_USER_POOL_H_
