#include "server/login/login_client.h"

#include <variant>

#include "account/account.h"

namespace lonems::server {

account::Account* LoginClient::account() {
  if (auto* authenticated = std::get_if<LoginAuthenticated>(&state_)) {
    return &authenticated->account;
  }
  if (auto* pin_accepted = std::get_if<LoginPinAccepted>(&state_)) {
    return &pin_accepted->account;
  }
  return nullptr;
}

const account::Account* LoginClient::account() const {
  if (const auto* authenticated = std::get_if<LoginAuthenticated>(&state_)) {
    return &authenticated->account;
  }
  if (const auto* pin_accepted = std::get_if<LoginPinAccepted>(&state_)) {
    return &pin_accepted->account;
  }
  return nullptr;
}

}  // namespace lonems::server
