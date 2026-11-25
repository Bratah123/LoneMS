#ifndef LONEMS_SERVER_CHANNEL_STAR_PLANET_WORLD_EVENTS_H_
#define LONEMS_SERVER_CHANNEL_STAR_PLANET_WORLD_EVENTS_H_

#include <asio/steady_timer.hpp>
#include <cstdint>
#include <expected>
#include <optional>
#include <vector>

#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field_instance.h"
#include "game/field/star_planet/world_event.h"
#include "game/star_planet/star_planet_rewards.h"
#include "user/user_fwd.h"
#include "util/rng.h"

namespace lonems::server {

class ChannelServer;

// What a Lucky Ticket draw tells Frilly's script
struct StarPlanetLuckyTicketResult {
  game::star_planet::StarPlanetClaimResult result =
      game::star_planet::StarPlanetClaimResult::kDone;
  int32_t marks = 0;
  bool can_redraw = false;
};

// Server-only. The Star Bingo or RPS invitation before its start
struct StarPlanetWorldEventInvitation {
  game::constants::StarPlanetWorldEventKind kind{};
  game::field::FieldClock::time_point start_at;
  std::vector<uint32_t> invited;
  std::vector<uint32_t> accepted;
};

// Server-only. One channel's Star Planet world events, on its game context
class StarPlanetWorldEvents {
 public:
  explicit StarPlanetWorldEvents(ChannelServer& server);

  void Start();
  void Stop();

  // !starevent: the invitation, the NPC or the photo op at once
  bool StartNow(game::constants::StarPlanetWorldEventKind kind);
  // !starevent stop: ends everything without awards
  void StopAll();

  // The user entered a field: the running event's state, or its end
  void OnFieldChanged(user::User& user);
  void OnUserLeave(uint32_t character_id);

  // An accepted invitation or a seat in Star Bingo or 1 vs 100 RPS
  [[nodiscard]] bool IsBusy(uint32_t character_id) const;
  // Also anyone who watches a running invitation event
  [[nodiscard]] bool InWorldEvent(const user::User& user) const;

  void AcceptInvitation(user::User& user, int32_t invitation_type);
  void CancelInvitation(user::User& user, int32_t invitation_type);
  void OnBingoCheckNumber(const user::User& user, uint32_t cell,
                          uint32_t number);
  void OnBingoCheckBingo(const user::User& user, uint32_t round);
  void OnRpsSelect(const user::User& user, uint32_t select);

  // The photo op celebrity clicked: the Star Points it gave
  [[nodiscard]] std::expected<int32_t, game::star_planet::StarPlanetClaimResult>
  TakePhoto(user::User& user, int32_t npc_template_id);
  [[nodiscard]] StarPlanetLuckyTicketResult DrawLuckyTicket(user::User& user);
  [[nodiscard]] StarPlanetLuckyTicketResult RedrawLuckyTicket(user::User& user);
  // The Star Points of the draw
  [[nodiscard]] std::expected<int32_t, game::star_planet::StarPlanetClaimResult>
  ClaimLuckyTicket(user::User& user);
  // The prize item of a first place, for 7 days. kind 0 is the Lucky Ticket
  [[nodiscard]] game::star_planet::StarPlanetClaimResult ClaimPrize(
      user::User& user, game::constants::StarPlanetWorldEventKind kind);
  [[nodiscard]] static bool HasPrize(
      const user::User& user, game::constants::StarPlanetWorldEventKind kind);

 private:
  void ScheduleTick();
  void Tick();
  void RunSchedule(int64_t now_millis, game::field::FieldClock::time_point now);
  void Fire(game::constants::StarPlanetWorldEventKind kind,
            game::field::FieldClock::time_point start_at, int64_t slot_minute);
  void OpenInvitation(game::constants::StarPlanetWorldEventKind kind,
                      game::field::FieldClock::time_point start_at);
  void StartInvitationEvent(game::field::FieldClock::time_point now);
  void StartPhotography(game::field::FieldClock::time_point now,
                        int64_t slot_minute);
  void StartLuckyTicket(game::field::FieldClock::time_point now,
                        int64_t slot_minute);
  void EndEvent(bool completed);
  void EndLuckyTicket();
  void ApplyAward(const game::field::star_planet::WorldEventAward& award,
                  game::constants::StarPlanetWorldEventKind kind) const;
  [[nodiscard]] bool CanBeInvited(
      const user::User& user,
      game::constants::StarPlanetWorldEventKind kind) const;
  [[nodiscard]] bool IsAccepted(uint32_t character_id) const;
  [[nodiscard]] game::field::Field* EventField() const;
  [[nodiscard]] bool IsStarPlanetOpen() const;

  ChannelServer& server_;
  asio::steady_timer timer_;
  util::Rng rng_;
  std::optional<StarPlanetWorldEventInvitation> invitation_;
  std::optional<game::field::star_planet::StarPlanetWorldEvent> event_;
  std::optional<game::field::star_planet::LuckyTicket> lucky_ticket_;
  // The LP 980 screen the client keeps until it is hidden again
  std::vector<uint32_t> screen_shown_;
  // The Unix minute of each slot start that already ran
  std::vector<int64_t> fired_;
  // The Unix minute the running photo op and Lucky Ticket slots started
  int64_t photo_slot_ = 0;
  int64_t lucky_ticket_slot_ = 0;
  bool ticking_ = false;
  bool stopped_ = false;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_STAR_PLANET_WORLD_EVENTS_H_
