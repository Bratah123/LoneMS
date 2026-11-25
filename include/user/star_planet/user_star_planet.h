#ifndef LONEMS_USER_STAR_PLANET_USER_STAR_PLANET_H_
#define LONEMS_USER_STAR_PLANET_USER_STAR_PLANET_H_

#include <array>
#include <chrono>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/field/field_state.h"
#include "game/star_planet/star_planet.h"
#include "game/star_planet/star_planet_data.h"
#include "game/star_planet/star_planet_rewards.h"
#include "user/user_fwd.h"

namespace lonems::user {

// KMST StarPlanetMatchingType. LP 339 shows the party caution for 2
enum class StarPlanetMatchingType : int32_t {
  kSolo = 0,
  kMatched = 1,
  kPartyPlay = 2,
};

// What a finished game reports for one member, computed by its run
struct StarPlanetOutcome {
  game::star_planet::StarPlanetMiniGame game =
      game::star_planet::StarPlanetMiniGame::kSpeedRps;
  StarPlanetMatchingType matching_type = StarPlanetMatchingType::kSolo;
  // LP 339 nResult: a placement, 1 win / 2 draw / 3 lose for Yut, a score
  int32_t result = 0;
  // 1-based placement among the members, 0 for a solo score game
  int32_t placement = 0;
  int64_t score = 0;
  bool win = false;
  bool lose = false;
  bool draw = false;
  // Placement points of the board game rank score, or the score itself
  int32_t rank_points = 0;
  int32_t star_points = 0;
  int32_t reward_points = 0;
  // Counted as played only with a score of at least 1
  bool played = true;
  // A leave before the end: a loss on the record, no goal, bonus or result
  bool forfeit = false;
};

// LP 339 of the last result, shown once on entering the exit map
struct PendingStarPlanetResult {
  game::star_planet::StarPlanetMiniGame game =
      game::star_planet::StarPlanetMiniGame::kSpeedRps;
  StarPlanetMatchingType matching_type = StarPlanetMatchingType::kSolo;
  int32_t result = 0;
  int32_t star_points = 0;
  int32_t reward_points = 0;
};

struct StarArenaReturn {
  game::star_planet::StarPlanetMiniGame game =
      game::star_planet::StarPlanetMiniGame::kSpeedRps;
  int32_t field_id = 0;
};

class UserStarPlanet {
 public:
  explicit UserStarPlanet(User& user);
  UserStarPlanet(const UserStarPlanet&) = delete;
  UserStarPlanet& operator=(const UserStarPlanet&) = delete;
  UserStarPlanet(UserStarPlanet&&) = delete;
  UserStarPlanet& operator=(UserStarPlanet&&) = delete;
  ~UserStarPlanet() = default;

  [[nodiscard]] const game::star_planet::StarPlanetBoard* board() const {
    return board_.get();
  }
  [[nodiscard]] const game::star_planet::StarPlanetBoardPtr& board_ptr() const {
    return board_;
  }
  // The channel's board, on entry and on every publish
  void SetBoard(game::star_planet::StarPlanetBoardPtr board);
  // The channel's data snapshot, on entry and on every reload
  void SetData(std::shared_ptr<const game::star_planet::StarPlanetData> data) {
    data_ = std::move(data);
  }
  [[nodiscard]] const game::star_planet::StarPlanetData* data() const {
    return data_.get();
  }

  [[nodiscard]] const game::character::StarPlanetRecord& record() const;
  [[nodiscard]] game::character::StarPlanetRecord& mutable_record();
  [[nodiscard]] int32_t grade(int64_t now) const;
  [[nodiscard]] game::star_planet::StarPlanetRank MakeRank(
      int64_t now, uint8_t index = game::constants::kStarPlanetRankAll) const;

  // After a SetField: the lobby QuestEx when it carried CharacterData
  void OnSetField(bool character_data);
  void SendPointQuestEx() const;
  void SendShiningStarQuestEx() const;
  void SendPenaltyQuestEx() const;
  void SendHighScoreQuestEx() const;
  // LP 482 to the field (to the user alone when not in a field)
  void BroadcastPointInfo(int32_t grade_before, int64_t now,
                          uint8_t index = game::constants::kStarPlanetRankAll);
  void SendPointInfo(uint8_t index, int64_t now) const;

  // Star Points outside a game: record, LP 482, QuestEx, board report
  void AddStarPoint(int32_t amount, std::string_view reason);
  // A matched game's result for this member (Party Play stores only LP 339)
  void ApplyResult(const StarPlanetOutcome& outcome);
  // Each round the record missed, oldest first. True when it changed
  bool SettleRound();

  // Saves the way back. A refusal is its chat notice
  [[nodiscard]] std::expected<game::field::TransferTarget, std::string_view>
  EnterStarPlanet(bool in_script);
  // The saved way back, or Henesys when that field is gone or a hub field
  [[nodiscard]] game::field::TransferTarget LeaveStarPlanet() const;
  // False while the last channel count answer is under 2 s old
  [[nodiscard]] bool TryUserCountRequest(int64_t steady_now);

  void OnEnterField(int32_t field_id);
  // The daily goals and counters restart once per StarPlanetDay
  void RefreshDay();
  // After a grade change: ends the benefits of the grades left behind
  void OnGradeChanged(int32_t grade_before, int64_t now);
  // After SettleRound moved to a new round: the round's benefits end
  void OnRoundSettled();
  // A matched game's daily goal counters and its Fortune Teller bonuses
  void CountDailyGoal(const StarPlanetOutcome& outcome);
  [[nodiscard]] int32_t FortuneStarPointBonus(int64_t now) const;
  [[nodiscard]] int32_t FortuneRewardPointBonus(int64_t now) const;
  [[nodiscard]] game::star_planet::StarPlanetClaimResult ClaimGradeReward();
  [[nodiscard]] game::star_planet::StarPlanetClaimResult ClaimShiningStarReward(
      int32_t pet_item_id);
  // QuestEx 43720 SPoint added at once. Returns the points paid
  int32_t ClaimUnpaidStarPoint();
  [[nodiscard]] game::star_planet::StarPlanetClaimResult CompleteDailyGoal(
      uint16_t quest_id);
  [[nodiscard]] int32_t ExpGaugePercent() const;
  [[nodiscard]] std::expected<int32_t, game::star_planet::StarPlanetClaimResult>
  RedeemExpGauge();
  [[nodiscard]] std::expected<game::star_planet::StarPlanetFortune,
                              game::star_planet::StarPlanetClaimResult>
  TellFortune();
  [[nodiscard]] game::star_planet::StarPlanetClaimResult BuyCafeDrink(
      int32_t item_id);
  [[nodiscard]] game::star_planet::StarPlanetClaimResult UseMountCoupon(
      int32_t item_id);
  // The Trend Shop opens only in the Luxury Goods Department
  [[nodiscard]] bool OpenTrendShop();
  void OnTrendShopSetAvatar(std::span<const int32_t> item_ids);
  void OnTrendShopRestoreAvatar();
  [[nodiscard]] game::star_planet::StarPlanetClaimResult CanPostScreenMessage(
      int64_t now) const;
  [[nodiscard]] game::star_planet::StarPlanetClaimResult PostScreenMessage(
      std::string_view text);

  // Into the open charge, cut to the daily cap. Returns what was given
  [[nodiscard]] int32_t GrantRewardPoints(int32_t amount, int64_t now);

  [[nodiscard]] const std::optional<PendingStarPlanetResult>& pending_result()
      const {
    return pending_result_;
  }
  [[nodiscard]] std::optional<PendingStarPlanetResult> TakePendingResult();

  // The Star Arena floor the last game was matched from
  [[nodiscard]] const std::optional<StarArenaReturn>& arena_return() const {
    return arena_return_;
  }
  void set_arena_return(const StarArenaReturn& arena_return) {
    arena_return_ = arena_return;
  }
  // The matching window's buttons share one slot. True takes it
  [[nodiscard]] bool TryMatchingRequest(
      std::chrono::steady_clock::time_point now);
  // CP 582 / 0 and / 5 per rank index, / 4 per user. True takes the slot
  [[nodiscard]] bool TryRankerListRequest(
      uint8_t index, std::chrono::steady_clock::time_point now);
  [[nodiscard]] bool TryRankInfoRequest(
      uint8_t index, std::chrono::steady_clock::time_point now);
  [[nodiscard]] bool TrySearchRequest(
      std::chrono::steady_clock::time_point now);

 private:
  void ResetDayIfNeeded(int64_t now);
  void Report() const;
  [[nodiscard]] const game::star_planet::StarPlanetData& rules() const;
  void OnNewDay();
  // Starts the goals the quest entry schedule cleared
  void StartDailyGoals();
  void SetRewardQuestEx(uint16_t quest_id, std::string_view key,
                        std::string_view value);
  void AddRewardQuestExCount(uint16_t quest_id, std::string_view key);
  void ResetRewardQuest(uint16_t quest_id);
  void RemoveBenefitSkill(int32_t skill_id);
  void TeachBenefitSkill(int32_t skill_id, int64_t date_expire);
  void SendTrendShopLook() const;
  bool trend_catalog_sent_ = false;
  bool in_star_planet_field_ = false;
  std::chrono::steady_clock::time_point last_trend_request_;
  User& user_;
  game::star_planet::StarPlanetBoardPtr board_;
  std::optional<PendingStarPlanetResult> pending_result_;
  std::optional<StarArenaReturn> arena_return_;
  std::chrono::steady_clock::time_point last_matching_request_;
  std::shared_ptr<const game::star_planet::StarPlanetData> data_;
  std::array<std::chrono::steady_clock::time_point,
             game::constants::kStarPlanetRankIndexCount>
      last_ranker_list_request_{};
  std::array<std::chrono::steady_clock::time_point,
             game::constants::kStarPlanetRankIndexCount>
      last_rank_info_request_{};
  std::chrono::steady_clock::time_point last_search_request_;
  int64_t next_user_count_request_ = 0;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_STAR_PLANET_USER_STAR_PLANET_H_
