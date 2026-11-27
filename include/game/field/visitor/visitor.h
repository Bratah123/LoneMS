#ifndef LONEMS_GAME_FIELD_VISITOR_VISITOR_H_
#define LONEMS_GAME_FIELD_VISITOR_VISITOR_H_

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

#include "game/constants/instance/visitor_constants.h"
#include "game/field/party_quest/party_quest.h"
#include "game/mob/changeable_mob.h"

namespace lonems::util {
class Rng;
}  // namespace lonems::util

namespace lonems::game::field {

// The order of constants::kVisitorModes
enum class VisitorMode : uint8_t {
  kAlienVisitors,
  kUltimate,
  kChaos,
};

// The order of constants::kVisitorRankLetters
enum class VisitorRank : uint8_t {
  kS,
  kA,
  kB,
  kC,
  kF,
};

[[nodiscard]] VisitorRank VisitorRankOf(std::chrono::milliseconds elapsed);
[[nodiscard]] std::optional<VisitorRank> VisitorRankOfLetter(
    std::string_view letter);
[[nodiscard]] int32_t VisitorBonusExp(VisitorMode mode, VisitorRank rank);
// 1 to 5 for a Bizarre Alien Dimension field or one of its copies, else 0
[[nodiscard]] int32_t VisitorStageOf(int32_t field_id);
[[nodiscard]] bool IsVisitorResultField(int32_t field_id);

struct VisitorReward {
  // 0 for none
  int32_t piece = 0;
  bool helmet = false;
};
// One member's completion roll from the run's summed rank points
[[nodiscard]] VisitorReward RollVisitorReward(VisitorMode mode, int32_t points,
                                              bool rare_boss_died,
                                              util::Rng& rng);

// QuestEx 17204 and 17205 as a new run shows them: no rank, no stage, no EXP
void BeginVisitorBoard(user::User& user);
// False for a step outside 1..6, which the rank board would draw nothing for
bool SetVisitorBoardStep(user::User& user, int32_t step);
// False for a stage outside 0..5, which the client indexes unchecked
bool SetVisitorBoardStage(user::User& user, int32_t stage);
// The stage's rank and bonus EXP, and the step past it. False outside 1..5
bool SetVisitorBoardRank(user::User& user, int32_t stage, VisitorRank rank,
                         int32_t bonus_exp);
// What the result board totals: the five QuestEx 17205 values
[[nodiscard]] int64_t VisitorBoardBonusExp(const character::CharacterData& data,
                                           VisitorMode mode);

class VisitorRules : public PartyQuestRules {
 public:
  explicit VisitorRules(const VisitorMode mode) : mode_(mode) {}

  void Configure(const PartyQuestStart& start) override;
  void PrepareField(Field& field) override;
  void OnAdmitted(const FieldInstance& instance, user::User& user) override;
  void OnUserEntered(const FieldInstance& instance, user::User& user,
                     int32_t field_id) override;
  void OnStageCleared(FieldInstance& instance, int32_t stage) override;
  void OnMobDied(FieldInstance& instance, const InstanceMobDied& mob) override;

  [[nodiscard]] VisitorMode mode() const { return mode_; }
  [[nodiscard]] bool rare_boss_died() const { return rare_boss_died_; }

 private:
  void PayFinalClear(const FieldInstance& instance) const;

  VisitorMode mode_;
  bool practice_ = false;
  // The Visitor stage whose rank clock runs, 0 before the first
  int32_t timed_stage_ = 0;
  std::chrono::steady_clock::time_point stage_start_;
  std::array<VisitorRank, constants::kVisitorStageCount> ranks_ = {
      VisitorRank::kF, VisitorRank::kF, VisitorRank::kF, VisitorRank::kF,
      VisitorRank::kF};
  bool rare_boss_died_ = false;
  // A stage reset by a command must not pay the final clear twice
  bool paid_ = false;
  std::optional<mob::ChangeableMobScaler> scaler_;
};

// The rules of the run the user stands in, null outside Alien Visitors
[[nodiscard]] VisitorRules* FindVisitorRules(const user::User& user);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_VISITOR_VISITOR_H_
