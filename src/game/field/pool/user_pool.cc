#include "game/field/pool/user_pool.h"

#include <algorithm>
#include <cstdint>

#include "net/packet.h"
#include "user/user.h"

namespace lonems::game::field {

void UserPool::Insert(user::User& user) { users_.push_back(&user); }

void UserPool::Erase(const user::User& user) noexcept {
  const auto found = std::ranges::find(users_, &user);
  if (found != users_.end()) {
    *found = users_.back();
    users_.pop_back();
  }
}

user::User* UserPool::Find(const uint32_t character_id) const {
  const auto found =
      std::ranges::find(users_, character_id, &user::User::character_id);
  return found == users_.end() ? nullptr : *found;
}

void UserPool::Broadcast(const net::OutPacket& packet,
                         const user::User* except) const {
  for (user::User* user : users_) {
    if (user != except) {
      user->socket().SendPacket(packet);
    }
  }
}

}  // namespace lonems::game::field
