#ifndef LONEMS_GAME_FIELD_STAR_PLANET_WORLD_EVENT_H_
#define LONEMS_GAME_FIELD_STAR_PLANET_WORLD_EVENT_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <variant>
#include <vector>

#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field_instance.h"
#include "game/star_planet/star_planet_data.h"
#include "game/star_planet/star_planet_rewards.h"
#include "net/packets/field/field_state_packet.h"
#include "user/user_fwd.h"
#include "util/rng.h"

namespace lonems::game::field {
class Field;
}  // namespace lonems::game::field

namespace lonems::game::field::star_planet {

using constants::StarPlanetWorldEventKind;

// A bingo card is 5 x 5 (CFieldState_HundredBingo::CreateBingoUI 0x88D950)
inline constexpr size_t kBingoCardSide = 5;
inline constexpr size_t kBingoCardCells = kBingoCardSide * kBingoCardSide;
// CUIThemeWorldBingoMC::AddHostNumber 0x891300 colours (n - 1) / 15 of 5
inline constexpr int32_t kBingoNumberCount = 75;
inline constexpr int32_t kBingoNumbersPerColumn = 15;
// Five rows, five columns and the two diagonals
inline constexpr size_t kBingoLineCount = 12;

// What a finished event gives one player still in its field
struct WorldEventAward {
  uint32_t character_id = 0;
  int32_t star_points = 0;
  bool first_place = false;
};

// Server-only. Star Bingo: the server deals the cards and draws the numbers
class HundredBingo {
 public:
  HundredBingo(std::span<const uint32_t> players,
               const game::star_planet::StarPlanetData& rules, util::Rng& rng);

  void Begin(const Field& field, FieldClock::time_point now);
  // False once the numbers or the winners ran out
  [[nodiscard]] bool Update(const Field& field, util::Rng& rng,
                            FieldClock::time_point now);
  // Stops the draws, the marks and the claims
  void OnFinish(const Field& field);
  void OnClose(const Field& field) const;
  void OnUserLeave(uint32_t character_id);
  [[nodiscard]] bool IsPlayer(uint32_t character_id) const;
  [[nodiscard]] bool HasPlayers() const;
  void AddAwards(std::vector<WorldEventAward>& awards) const;

  void OnCheckNumber(const user::User& user, uint32_t cell, uint32_t number);
  void OnCheckBingo(const Field& field, const user::User& user, uint32_t round,
                    FieldClock::time_point now);

 private:
  struct Card {
    uint32_t character_id = 0;
    std::array<int32_t, kBingoCardCells> numbers{};
    uint32_t marked = 0;
    uint32_t lines = 0;
    int32_t rank = 0;
    bool present = true;
    FieldClock::time_point last_claim;
  };

  [[nodiscard]] Card* Find(uint32_t character_id);
  void SendToPlayers(const Field& field, const net::OutPacket& packet) const;

  std::vector<Card> cards_;
  std::array<int32_t, kBingoNumberCount> order_{};
  std::array<bool, kBingoNumberCount + 1> drawn_{};
  int32_t drawn_count_ = 0;
  int32_t max_numbers_ = 0;
  int32_t winner_cap_ = 0;
  int32_t winners_ = 0;
  std::array<int32_t, 3> star_points_{};
  std::chrono::milliseconds draw_interval_{};
  FieldClock::time_point next_draw_;
  bool playing_ = false;
};

// Server-only. 1 vs 100 Rock-Paper-Scissors against the host's hand
class HundredRps {
 public:
  HundredRps(std::span<const uint32_t> players,
             const game::star_planet::StarPlanetData& rules);

  void Begin(const Field& field, FieldClock::time_point now);
  [[nodiscard]] bool Update(const Field& field, util::Rng& rng,
                            FieldClock::time_point now);
  void OnFinish(const Field& field) const;
  void OnClose(const Field& field) const;
  // The players' heads for a user who enters mid-game
  void SendJoin(const user::User& user) const;
  void OnUserLeave(uint32_t character_id);
  [[nodiscard]] bool IsPlayer(uint32_t character_id) const;
  [[nodiscard]] bool HasPlayers() const;
  void AddAwards(std::vector<WorldEventAward>& awards) const;

  void OnSelect(const Field& field, const user::User& user, uint32_t select);

 private:
  enum class Step : uint8_t {
    kWaiting,
    kRound,
    kCountDown,
    kSelect,
    kResult,
  };
  struct Player {
    uint32_t character_id = 0;
    bool alive = true;
    bool present = true;
    net::packets::field_state::HundredRpsSelect select =
        net::packets::field_state::HundredRpsSelect::kNone;
    int32_t rounds_won = 0;
  };

  void StartRound(const Field& field, int32_t round,
                  FieldClock::time_point now);
  void Resolve(const Field& field, util::Rng& rng, FieldClock::time_point now);
  void SendToPlayers(const Field& field, const net::OutPacket& packet) const;
  [[nodiscard]] int32_t AliveCount() const;

  std::vector<Player> players_;
  int32_t round_ = 0;
  int32_t max_rounds_ = 0;
  std::array<int32_t, 3> star_points_{};
  Step step_ = Step::kWaiting;
  FieldClock::time_point step_end_;
  bool last_round_ = false;
};

// Server-only. The Celebrity Photo Op: two posing NPCs on the plaza stage
class PhotographyGame {
 public:
  explicit PhotographyGame(const game::star_planet::StarPlanetData& rules,
                           FieldClock::time_point now);

  void Begin(Field& field, FieldClock::time_point now);
  [[nodiscard]] bool Update(Field* field, util::Rng& rng,
                            FieldClock::time_point now);
  void OnFinish(Field& field) const;
  static void OnClose(const Field& field);
  void RemoveCelebrities(Field& field) const;
  // The celebrities when they are missing, then their poses
  void SendJoin(Field& field, const user::User& user,
                FieldClock::time_point now) const;
  void OnUserLeave(uint32_t) {}
  [[nodiscard]] static bool IsPlayer(uint32_t) { return false; }
  // One picture per player, worth the pose of the NPC at the click
  [[nodiscard]] std::expected<int32_t, game::star_planet::StarPlanetClaimResult>
  TakePhoto(const user::User& user, int32_t npc_template_id);

 private:
  struct Celebrity {
    int32_t template_id = 0;
    int32_t pose = 1;
  };

  static void SpawnCelebrities(Field& field);
  void SendPoses(const Field& field, FieldClock::time_point now) const;

  std::array<Celebrity, 2> celebrities_{};
  std::array<int32_t, 4> star_points_{};
  std::vector<uint32_t> photographed_;
  FieldClock::time_point next_pose_;
  FieldClock::time_point end_;
};

// Server-only. One running field state event of a Star Planet channel
class StarPlanetWorldEvent {
 public:
  StarPlanetWorldEvent(StarPlanetWorldEventKind kind, int32_t field_id,
                       std::span<const uint32_t> players,
                       const game::star_planet::StarPlanetData& rules,
                       util::Rng& rng, FieldClock::time_point now);

  [[nodiscard]] StarPlanetWorldEventKind kind() const { return kind_; }
  [[nodiscard]] int32_t field_id() const { return field_id_; }
  // A seated player of Star Bingo or 1 vs 100 RPS still in the event
  [[nodiscard]] bool IsPlayer(uint32_t character_id) const;
  // The invitation events refuse the cash shop and channel changes
  [[nodiscard]] bool HoldsField() const;

  // False once it ended. Close it then
  [[nodiscard]] bool Update(Field* field, util::Rng& rng,
                            FieldClock::time_point now);
  // The screen, the field state and the game for a user who enters
  void OnUserEnter(Field& field, const user::User& user,
                   FieldClock::time_point now);
  void OnUserLeave(uint32_t character_id);
  // Removes the field state. The awards when the event ran to its end
  [[nodiscard]] std::vector<WorldEventAward> Close(Field* field,
                                                   bool completed);

  void OnBingoCheckNumber(const user::User& user, uint32_t cell,
                          uint32_t number);
  void OnBingoCheckBingo(const Field& field, const user::User& user,
                         uint32_t round, FieldClock::time_point now);
  void OnRpsSelect(const Field& field, const user::User& user, uint32_t select);
  [[nodiscard]] std::expected<int32_t, game::star_planet::StarPlanetClaimResult>
  TakePhoto(const user::User& user, int32_t npc_template_id);

 private:
  enum class Phase : uint8_t {
    kWaiting,
    kPlaying,
    kFinishing,
  };

  [[nodiscard]] net::packets::field_state::FieldStateType state_type() const;

  StarPlanetWorldEventKind kind_;
  int32_t field_id_ = 0;
  Phase phase_ = Phase::kWaiting;
  FieldClock::time_point start_at_;
  FieldClock::time_point end_at_;
  std::variant<HundredBingo, HundredRps, PhotographyGame> game_;
};

// Frilly's ticket shows three marks, each Lucky or not
inline constexpr int32_t kLuckyTicketMarkCount = 3;

// The Lucky Ticket draw a player has not cashed in yet
struct LuckyTicketDraw {
  int32_t marks = 0;
  bool can_redraw = false;
};

// Server-only. Frilly's Lucky Ticket: one draw per player while she stays
class LuckyTicket {
 public:
  LuckyTicket(const game::star_planet::StarPlanetData& rules,
              FieldClock::time_point now);

  [[nodiscard]] bool Expired(FieldClock::time_point now) const {
    return now >= end_;
  }
  // Frilly when she is missing from the plaza
  static void SpawnFrilly(Field& field);
  static void RemoveFrilly(Field& field);

  // The ticket is used at once, so a cancelled talk loses it
  [[nodiscard]] std::expected<LuckyTicketDraw,
                              game::star_planet::StarPlanetClaimResult>
  Draw(uint32_t character_id, bool blessed, bool trial, util::Rng& rng);
  // Trial and Error: one second draw replaces the first
  [[nodiscard]] std::expected<int32_t, game::star_planet::StarPlanetClaimResult>
  Redraw(uint32_t character_id, bool blessed, util::Rng& rng);
  // The marks of the draw, which ends it
  [[nodiscard]] std::expected<int32_t, game::star_planet::StarPlanetClaimResult>
  Claim(uint32_t character_id);

 private:
  struct Pending {
    uint32_t character_id = 0;
    int32_t marks = 0;
    bool can_redraw = false;
  };

  [[nodiscard]] int32_t RollMarks(bool blessed, util::Rng& rng) const;

  int32_t mark_percent_ = 0;
  int32_t blessed_percent_ = 0;
  std::vector<uint32_t> drawn_;
  std::vector<Pending> pending_;
  FieldClock::time_point end_;
};

}  // namespace lonems::game::field::star_planet

#endif  // LONEMS_GAME_FIELD_STAR_PLANET_WORLD_EVENT_H_
