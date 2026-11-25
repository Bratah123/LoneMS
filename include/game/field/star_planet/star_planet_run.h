#ifndef LONEMS_GAME_FIELD_STAR_PLANET_STAR_PLANET_RUN_H_
#define LONEMS_GAME_FIELD_STAR_PLANET_STAR_PLANET_RUN_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field_instance.h"
#include "game/star_planet/star_planet_data.h"
#include "user/star_planet/user_star_planet.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {
class FieldManager;
}  // namespace lonems::game::field

namespace lonems::game::field::star_planet {

// The FieldInstanceConfig name of every Star Planet game instance
inline constexpr std::string_view kStarPlanetRunName = "StarPlanetRun";
// 56 hub users, two per smallest table
inline constexpr size_t kMaxStarPlanetRuns = 28;

struct StarPlanetRunStart {
  constants::StarPlanetMiniGame game = constants::StarPlanetMiniGame::kOneCard;
  user::StarPlanetMatchingType matching_type =
      user::StarPlanetMatchingType::kMatched;
  // Seat order: the queue's order, the party leader first for Party Play
  std::vector<uint32_t> members;
  std::shared_ptr<const game::star_planet::StarPlanetData> data;
};

struct StarPlanetRunMember {
  uint32_t character_id = 0;
  bool entered = false;
  // Left before the end. A forfeit was recorded when it was leaving
  bool gone = false;
  // 1-based, 0 until the game ranks the member
  int32_t placement = 0;
  int64_t score = 0;
  bool draw = false;
  // Ranked when eliminated, before the end. A later leave is no forfeit
  bool settled = false;
};

// Server-only. The base of every Star Planet game instance
class StarPlanetRun : public FieldInstanceOwner {
 public:
  explicit StarPlanetRun(StarPlanetRunStart start);

  [[nodiscard]] constants::StarPlanetMiniGame game() const {
    return start_.game;
  }
  [[nodiscard]] user::StarPlanetMatchingType matching_type() const {
    return start_.matching_type;
  }
  [[nodiscard]] const game::star_planet::StarPlanetData& data() const {
    return *start_.data;
  }
  // The game's rule in the data snapshot the run started with, else null
  [[nodiscard]] const game::star_planet::StarPlanetGameRule* rule() const {
    return rule_;
  }
  [[nodiscard]] std::span<const StarPlanetRunMember> members() const {
    return members_;
  }
  [[nodiscard]] bool ended() const { return ended_; }

  void OnStart(FieldInstance& instance) final;
  void OnEnter(FieldInstance& instance, user::User& user,
               int32_t field_id) final;
  void OnLeave(FieldInstance& instance, uint32_t character_id,
               int32_t field_id) final;
  void OnMemberLeaving(FieldInstance& instance, user::User& user) final;
  void OnMobDie(FieldInstance&, const InstanceMobDied&) override {}
  void OnTimer(FieldInstance& instance, std::string_view name) final;
  void OnEnd(FieldInstance& instance, FieldInstanceEndReason reason) final;

 protected:
  // Before the first member enters: a game's time limit and timers
  virtual void OnRunStart(FieldInstance&) {}
  // The member stands in the arena
  virtual void OnMemberEnter(FieldInstance&, user::User&) {}
  // Every member entered, or the enter grace passed with one inside
  virtual void OnAllEntered(FieldInstance&) {}
  // A member left before the end. Its forfeit is already recorded
  virtual void OnMemberGone(FieldInstance&, uint32_t) {}
  virtual void OnGameTimer(FieldInstance&, std::string_view) {}
  // The instance's time limit passed. The default reports the standings
  virtual void OnTimeLimit(FieldInstance& instance);

  [[nodiscard]] StarPlanetRunMember* FindMember(uint32_t character_id);
  // Members that entered and have not left
  [[nodiscard]] size_t present_count() const;
  void SetScore(uint32_t character_id, int64_t score);
  void SetPlacement(uint32_t character_id, int32_t placement, bool draw);
  // Highest score first, equal scores by seat like the client's ranking
  void PlaceByScore();
  // Records the present members now. A later leave is no forfeit
  void SettleResults(FieldInstance& instance);
  // Records an eliminated member now, at its final placement
  void SettleMember(FieldInstance& instance, uint32_t character_id,
                    int32_t placement);
  // Settles unless already settled, then the instance warps all to the exit
  void EndGame(FieldInstance& instance);
  // Ends with nothing recorded
  void AbortGame(FieldInstance& instance);

 private:
  [[nodiscard]] user::StarPlanetOutcome MakeOutcome(
      const StarPlanetRunMember& member) const;
  void ReportResults(FieldInstance& instance);
  void RecordForfeit(user::User& user, StarPlanetRunMember& member) const;
  void CheckAllEntered(FieldInstance& instance);

  StarPlanetRunStart start_;
  const game::star_planet::StarPlanetGameRule* rule_ = nullptr;
  std::vector<StarPlanetRunMember> members_;
  bool all_entered_ = false;
  bool settled_ = false;
  bool ended_ = false;
};

using StarPlanetRunFactory =
    std::unique_ptr<StarPlanetRun> (*)(StarPlanetRunStart start);

// Each game's file registers its run once, at static initialization
bool RegisterStarPlanetRun(constants::StarPlanetMiniGame game,
                           StarPlanetRunFactory factory);
// A game without a registered run is not offered by its NPC
[[nodiscard]] bool HasStarPlanetRun(constants::StarPlanetMiniGame game);
[[nodiscard]] size_t CountStarPlanetRuns(const FieldManager& manager);
// Null when the instance was refused or nobody entered
FieldInstance* StartStarPlanetRun(FieldManager& manager,
                                  StarPlanetRunStart start,
                                  std::span<user::User* const> users,
                                  FieldClock::time_point now);
// The open run of the user's field, else null
[[nodiscard]] StarPlanetRun* StarPlanetRunOf(const user::User& user);

// LP 339 from the pending result, once. False when none is pending
bool SendStarPlanetResult(user::User& user);
// The decline and forfeit penalty on the record, then QuestEx 43611
void ApplyMatchingPenalty(user::User& user, int32_t seconds);

}  // namespace lonems::game::field::star_planet

#endif  // LONEMS_GAME_FIELD_STAR_PLANET_STAR_PLANET_RUN_H_
