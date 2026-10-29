#include "server/login/login_client.h"

#include <chrono>
#include <variant>

#include "account/account.h"
#include "game/character/character_card.h"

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
