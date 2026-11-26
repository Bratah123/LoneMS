#ifndef LONEMS_SERVER_CHANNEL_STAR_PLANET_MATCHING_H_
#define LONEMS_SERVER_CHANNEL_STAR_PLANET_MATCHING_H_

#include <array>
#include <asio/steady_timer.hpp>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

#include "game/constants/star_planet/star_planet_constants.h"
#include "game/star_planet/star_planet_data.h"
#include "net/packets/field/star_planet_matching_packet.h"
#include "user/star_planet/user_star_planet.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::server {

class ChannelServer;

using StarPlanetMatchingClock = std::chrono::steady_clock;

// CUIStarPlanetMatching m_nState as the server sees it
enum class StarPlanetTicketState : uint8_t {
  kWindowOpen,
  kRegistered,
  kWaitAssent,
  kTransfer,
};

// Server-only. One channel's Star Planet matching, on its game context
class StarPlanetMatching {
 public:
  explicit StarPlanetMatching(ChannelServer& server);

  // The rules new windows and runs read
  [[nodiscard]] std::shared_ptr<const game::star_planet::StarPlanetData> data()
      const;

  // LP 1164 for the game. False when it has no run or the user is busy
  bool OpenWindow(user::User& user, game::constants::StarPlanetMiniGame game,
                  int32_t arena_field_id);
  // !stargame: straight to the transfer, without a window
  bool StartDirect(user::User& user, game::constants::StarPlanetMiniGame game,
                   bool solo, int32_t arena_field_id);
  // CP 601
  void Register(user::User& user, int32_t game_id);
  // CP 602
  void UnRegister(user::User& user, int32_t game_id);
  // CP 604
  void JoinPartyPlay(user::User& user, int32_t game_id);
  // CP 605
  void TransferAssent(user::User& user, int32_t game_id);
  // CP 606
  void CloseWindow(const user::User& user, int32_t game_id);
  // An option other than 0 must be owned
  static void SetCustomizingOption(user::User& user, int32_t game_id,
                                   int32_t category, int32_t option);
  // CP 583 from the exit map: the arena floor, then the game's window
  void Reenter(user::User& user);
  // CP 584 and Furball: from the exit map back to the arena floor
  bool ReturnToArena(user::User& user) const;

  // In a queue, an assent or a transfer
  [[nodiscard]] bool IsBusy(uint32_t character_id) const;
  // An assent or a transfer holds the user on this channel
  [[nodiscard]] bool BlocksMigration(uint32_t character_id) const;

  // Before the user leaves the channel or the game
  void OnUserLeave(uint32_t character_id);
  void OnFieldChanged(const user::User& user);
  void OnPartyChanged(const user::User& user);
  void Stop();

 private:
  struct Ticket {
    uint32_t character_id = 0;
    game::constants::StarPlanetMiniGame game =
        game::constants::StarPlanetMiniGame::kOneCard;
    StarPlanetTicketState state = StarPlanetTicketState::kWindowOpen;
    user::StarPlanetMatchingType matching_type =
        user::StarPlanetMatchingType::kMatched;
    // Queue order. A ticket back from an assent keeps it
    uint64_t order = 0;
    // The group of an assent or a transfer, 0 for none
    uint64_t match_id = 0;
    bool assented = false;
    StarPlanetMatchingClock::time_point registered =
        StarPlanetMatchingClock::time_point::min();
    StarPlanetMatchingClock::time_point deadline =
        StarPlanetMatchingClock::time_point::min();
  };

  [[nodiscard]] std::vector<Ticket>& Bucket(
      game::constants::StarPlanetMiniGame game);
  [[nodiscard]] const std::vector<Ticket>& Bucket(
      game::constants::StarPlanetMiniGame game) const;
  Ticket& AddTicket(Ticket ticket);
  [[nodiscard]] Ticket* Find(uint32_t character_id);
  [[nodiscard]] const Ticket* Find(uint32_t character_id) const;
  [[nodiscard]] std::vector<Ticket*> MatchOf(uint64_t match_id);
  void Erase(uint32_t character_id);
  void EraseMatch(uint64_t match_id);
  void SendError(uint32_t character_id,
                 game::constants::StarPlanetMiniGame game,
                 net::packets::star_planet_matching::StarPlanetMatchingErrorCode
                     error) const;
  // QuestEx 43611 and LP 1169 14 when a penalty runs. True when refused
  bool RefusePenalized(user::User& user,
                       game::constants::StarPlanetMiniGame game) const;
  void Transfer(std::span<Ticket* const> group,
                StarPlanetMatchingClock::time_point now);
  // A member broke the group: the others go back to the queue or end
  void BreakMatch(uint64_t match_id, uint32_t breaker_id, bool penalty,
                  StarPlanetMatchingClock::time_point now);
  void TryMatch(game::constants::StarPlanetMiniGame game,
                StarPlanetMatchingClock::time_point now);
  void StartRun(uint64_t match_id);
  void Tick();
  void ScheduleTick();

  ChannelServer& server_;
  asio::steady_timer timer_;
  bool ticking_ = false;
  bool stopped_ = false;
  uint64_t next_order_ = 1;
  uint64_t next_match_id_ = 1;
  std::array<std::vector<Ticket>, game::constants::kStarPlanetRankIndexCount>
      buckets_;
  std::unordered_map<uint32_t, game::constants::StarPlanetMiniGame> game_of_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_STAR_PLANET_MATCHING_H_
