#ifndef LONEMS_GAME_FIELD_STAR_PLANET_STAR_PLANET_RPS_H_
#define LONEMS_GAME_FIELD_STAR_PLANET_STAR_PLANET_RPS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "game/field/star_planet/star_planet_run.h"
#include "net/packets/field/star_planet_rps_packet.h"
#include "util/rng.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field::star_planet {

// What one UIMiniGame.img/starPlanetRPS/mission/<type>/<sub> picture asks
enum class RpsMissionGoal : uint8_t {
  kWin,
  kDraw,
  kLose,
  kNotWin,
  kNotDraw,
  kNotLose,
  kRock,
  kPaper,
  kScissors,
};

struct RpsMission {
  uint8_t sub_count = 0;
  std::array<RpsMissionGoal, 3> subs{};
};

// Server-chosen Speed RPS rules
inline constexpr int32_t kRpsLives = 3;
inline constexpr std::chrono::minutes kRpsTimeLimit{30};
inline constexpr std::chrono::milliseconds kRpsCountDown{4000};
inline constexpr std::chrono::milliseconds kRpsReadyToStart{1000};
inline constexpr int32_t kRpsFirstSelectLimitMs = 3000;
inline constexpr int32_t kRpsSelectLimitStepMs = 100;
inline constexpr int32_t kRpsMinSelectLimitMs = 1000;
inline constexpr std::chrono::milliseconds kRpsSelectGrace{500};
// The next round when the client's CP 789 never comes
inline constexpr std::chrono::milliseconds kRpsResultDialog{6000};
// Points per cleared mission by the streak before it, the last one repeats
inline constexpr std::array<int32_t, 7> kRpsStreakScores{10, 11, 12, 13,
                                                         15, 17, 20};

// CUIMissionRps::OnStart 0x861BE0 opens a round only for a WZ picture
[[nodiscard]] const RpsMission* FindRpsMission(int32_t type);
// Whether a hand and its outcome against the server's hand clear a goal
[[nodiscard]] bool ClearsRpsGoal(
    RpsMissionGoal goal, net::packets::star_planet_rps::RpsSelect hand,
    net::packets::star_planet_rps::RpsResult result);
// The outcome of the user's hand against the server's
[[nodiscard]] net::packets::star_planet_rps::RpsResult RpsOutcome(
    net::packets::star_planet_rps::RpsSelect user_hand,
    net::packets::star_planet_rps::RpsSelect server_hand);

// fieldType 100, Speed RPS: one player, rounds of one mission picture each
class StarPlanetRpsRun final : public StarPlanetRun {
 public:
  explicit StarPlanetRpsRun(StarPlanetRunStart start);

  // CP 788
  void OnUserSelect(FieldInstance& instance, user::User& user,
                    net::packets::star_planet_rps::RpsSelect hand);
  // CP 789
  void OnAnswer(FieldInstance& instance, user::User& user);
  // The score so far counts
  void OnLeaveRequest(FieldInstance& instance, user::User& user);

 protected:
  void OnRunStart(FieldInstance& instance) override;
  void OnAllEntered(FieldInstance& instance) override;
  void OnGameTimer(FieldInstance& instance, std::string_view name) override;
  void OnTimeLimit(FieldInstance& instance) override;

 private:
  enum class Phase : uint8_t {
    kWaiting,
    kCountDown,
    kReady,
    kSelect,
    kResult,
    kDone,
  };

  [[nodiscard]] net::packets::star_planet_rps::RpsScore MakeScore(
      const user::User& user) const;
  [[nodiscard]] user::User* Player(const FieldInstance& instance) const;
  [[nodiscard]] int32_t SelectLimitMs() const;
  void SendReady(FieldInstance& instance);
  void SendStart(FieldInstance& instance);
  void Resolve(FieldInstance& instance, user::User& user,
               net::packets::star_planet_rps::RpsSelect hand);
  void NextRound(FieldInstance& instance);
  void Finish(FieldInstance& instance);

  util::Rng rng_;
  Phase phase_ = Phase::kWaiting;
  int32_t round_ = 1;
  int32_t lives_ = kRpsLives;
  int32_t streak_ = 0;
  int64_t score_ = 0;
  int32_t mission_type_ = 0;
  int32_t mission_sub_ = 0;
  net::packets::star_planet_rps::RpsSelect server_hand_ =
      net::packets::star_planet_rps::RpsSelect::kRock;
};

// The open Speed RPS run of the user's field, else null
[[nodiscard]] StarPlanetRpsRun* StarPlanetRpsRunOf(const user::User& user);

}  // namespace lonems::game::field::star_planet

#endif  // LONEMS_GAME_FIELD_STAR_PLANET_STAR_PLANET_RPS_H_
