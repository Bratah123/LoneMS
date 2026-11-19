#ifndef LONEMS_GAME_EVOLVING_EVOLVING_ENTRY_H_
#define LONEMS_GAME_EVOLVING_EVOLVING_ENTRY_H_

#include <asio/steady_timer.hpp>
#include <chrono>
#include <cstdint>
#include <vector>

#include "game/evolving/evolving_system.h"
#include "world/party/party.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::server {
class ChannelServer;
}  // namespace lonems::server

namespace lonems::game::evolving {

class EvolvingEntry {
 public:
  explicit EvolvingEntry(server::ChannelServer& server);

  void TryEnter(user::User& user, uint32_t character_id, bool party_mode);
  void Cancel(const user::User& user);
  void OnLeave(uint32_t character_id);
  void OnFieldChanged(const user::User& user);
  void OnPartyChanged(const user::User& user);
  void Stop();

 private:
  struct Invitation {
    uint32_t leader_id = 0;
    world::party::PartyMembers party;
    Circuit circuit{};
    std::chrono::steady_clock::time_point deadline;
    [[nodiscard]] bool Has(uint32_t character_id) const;
  };

  void Close(const Invitation& entry, const user::User* canceller) const;
  void Finish(const Invitation& entry);
  void Schedule();

  server::ChannelServer& server_;
  asio::steady_timer timer_;
  bool waiting_ = false;
  std::vector<Invitation> entries_;
};

}  // namespace lonems::game::evolving

#endif  // LONEMS_GAME_EVOLVING_EVOLVING_ENTRY_H_
