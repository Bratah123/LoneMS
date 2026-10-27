#ifndef LONEMS_GAME_FIELD_POOL_USER_POOL_H_
#define LONEMS_GAME_FIELD_POOL_USER_POOL_H_

#include <algorithm>
#include <cstdint>
#include <span>
#include <vector>

#include "net/packet.h"
#include "user/user.h"

namespace lonems::game::field {

// Client CUserPool. Users keep their character id as the object id.
class UserPool {
 public:
  void Insert(user::User& user) { users_.push_back(&user); }

  void Erase(const user::User& user) {
    const auto found = std::ranges::find(users_, &user);
    if (found != users_.end()) {
      *found = users_.back();
      users_.pop_back();
    }
  }

  [[nodiscard]] user::User* Find(const uint32_t character_id) const {
    const auto found =
        std::ranges::find(users_, character_id, &user::User::character_id);
    return found == users_.end() ? nullptr : *found;
  }

  [[nodiscard]] std::span<user::User* const> users() const { return users_; }
  [[nodiscard]] bool empty() const { return users_.empty(); }

  void Broadcast(const net::OutPacket& packet,
                 const user::User* except = nullptr) const {
    for (user::User* user : users_) {
      if (user != except) {
        user->socket().SendPacket(packet);
      }
    }
  }

 private:
  std::vector<user::User*> users_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_USER_POOL_H_
