#include "server/login/login_client.h"

#include <chrono>
#include <optional>
#include <utility>
#include <variant>

#include "account/account.h"
#include "game/character/character_card.h"
#include "util/log.h"

namespace lonems::server {

namespace {

// Network delay can bring two SaveDeck sends closer than 5000 ms
constexpr std::chrono::milliseconds kCharacterCardUpdateSlack{1000};

}  // namespace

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

std::optional<SessionId> LoginClient::session() const {
  if (const auto* authenticated = std::get_if<LoginAuthenticated>(&state_)) {
    return authenticated->session;
  }
  if (const auto* pin_accepted = std::get_if<LoginPinAccepted>(&state_)) {
    return pin_accepted->session;
  }
  return std::nullopt;
}

void LoginClient::BeginRequest(const LoginRequest request) {
  if (pending_request_) {
    util::LogWarn("[LoginServer] {} began request {} while {} was pending.",
                  socket_->address(), std::to_underlying(request),
                  std::to_underlying(*pending_request_));
  }
  pending_request_ = request;
}

void LoginClient::EndRequest(const LoginRequest request) {
  if (pending_request_ != request) {
    util::LogWarn("[LoginServer] {} ended request {} while {} was pending.",
                  socket_->address(), std::to_underlying(request),
                  pending_request_
                      ? static_cast<int>(std::to_underlying(*pending_request_))
                      : -1);
  }
  pending_request_.reset();
}

bool LoginClient::TryUpdateCharacterCard(
    const std::chrono::steady_clock::time_point now) {
  const std::optional<std::chrono::steady_clock::time_point> last =
      last_character_card_update_;
  last_character_card_update_ = now;
  return !last ||
         now - *last >= std::chrono::milliseconds(
                            game::character::kCharacterCardSaveIntervalMillis) -
                            kCharacterCardUpdateSlack;
}

}  // namespace lonems::server
