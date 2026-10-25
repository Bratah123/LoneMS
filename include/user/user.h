#ifndef LONEMS_USER_USER_H_
#define LONEMS_USER_USER_H_

#include <cstdint>
#include <memory>
#include <utility>

#include "net/client_socket.h"

namespace lonems::user {

class User : public std::enable_shared_from_this<User> {
 public:
  User(std::shared_ptr<net::ClientSocket> socket, uint32_t account_id,
       uint32_t character_id)
      : socket_(std::move(socket)),
        account_id_(account_id),
        character_id_(character_id) {}

  [[nodiscard]] net::ClientSocket& socket() const { return *socket_; }
  [[nodiscard]] uint32_t account_id() const { return account_id_; }
  [[nodiscard]] uint32_t character_id() const { return character_id_; }

 private:
  std::shared_ptr<net::ClientSocket> socket_;
  uint32_t account_id_;
  uint32_t character_id_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_USER_H_
