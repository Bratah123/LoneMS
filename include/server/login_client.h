#ifndef LONEMS_SERVER_LOGIN_CLIENT_H_
#define LONEMS_SERVER_LOGIN_CLIENT_H_

#include <memory>
#include <utility>
#include <variant>

#include "account/account.h"
#include "net/client_socket.h"
#include "net/packets/login_packet.h"

namespace lonems::server {

struct LoginConnected {};

struct LoginAuthenticated {
  account::Account account;
  bool pin_change_allowed = false;
};

struct LoginPinAccepted {
  account::Account account;
};

using LoginState =
    std::variant<LoginConnected, LoginAuthenticated, LoginPinAccepted>;

class LoginClient : public std::enable_shared_from_this<LoginClient> {
 public:
  explicit LoginClient(std::shared_ptr<net::ClientSocket> socket)
      : socket_(std::move(socket)) {}

  [[nodiscard]] net::ClientSocket& socket() const { return *socket_; }

  [[nodiscard]] LoginState& state() { return state_; }
  [[nodiscard]] const LoginState& state() const { return state_; }
  [[nodiscard]] account::Account* account();
  [[nodiscard]] const account::Account* account() const;

  [[nodiscard]] bool request_pending() const { return request_pending_; }
  void set_request_pending(bool pending) { request_pending_ = pending; }

  [[nodiscard]] const net::packets::login::ClientKey& client_key() const {
    return client_key_;
  }
  void set_client_key(const net::packets::login::ClientKey& key) {
    client_key_ = key;
  }

 private:
  std::shared_ptr<net::ClientSocket> socket_;
  LoginState state_;
  bool request_pending_ = false;
  net::packets::login::ClientKey client_key_{};
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_LOGIN_CLIENT_H_
