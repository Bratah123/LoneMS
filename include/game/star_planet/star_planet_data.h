#ifndef LONEMS_GAME_STAR_PLANET_STAR_PLANET_DATA_H_
#define LONEMS_GAME_STAR_PLANET_STAR_PLANET_DATA_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "game/constants/star_planet/star_planet_constants.h"
#include "util/load_error.h"

namespace lonems::game::star_planet {

inline constexpr size_t kStarPlanetMaxPlaces = 5;

struct StarPlanetGameRule {
  constants::StarPlanetMiniGame game = constants::StarPlanetMiniGame::kOneCard;
  int32_t min_users = 1;
  int32_t max_users = 1;
  int32_t party_min_users = 0;
  int32_t party_max_users = 0;
  // By placement, first place at index 0
  std::array<int32_t, kStarPlanetMaxPlaces> reward_points{};
  std::array<int32_t, kStarPlanetMaxPlaces> star_points{};
  // Placement points summed into the round's rank score
  std::array<int32_t, kStarPlanetMaxPlaces> rank_points{};
  // Star Points are (score - base) / step above the base, else 0
  int64_t score_reward_threshold = 0;
  int32_t score_reward_points = 0;
  int64_t score_star_point_base = 0;
  int64_t score_star_point_step = 0;
};

enum class StarPlanetGoalKind : uint8_t {
  kPlay,
  kWin,
};

struct StarPlanetDailyGoal {
  int32_t tier = 0;
  uint16_t quest_id = 0;
  StarPlanetGoalKind kind = StarPlanetGoalKind::kPlay;
  int32_t count = 0;
  int32_t reward_points = 0;
  int32_t star_points = 0;
};

struct StarPlanetWorldEventSlot {
  // The LP 981 field state type, or 0 for the Lucky Ticket NPC
  int32_t kind = 0;
  int32_t minute = 0;
};

struct StarPlanetTrendItem {
  int32_t item_id = 0;
};

struct StarPlanetCafeItem {
  int32_t item_id = 0;
  int32_t price = 0;
};

struct StarPlanetData {
  // Round end: local weekday (0 Sunday) and hour
  int32_t round_weekday = 4;
  int32_t round_hour = 0;
  int32_t shining_star_star_point_ranks = 100;
  int32_t shining_star_game_ranks = 5;
  int32_t ranker_list_size = 100;
  int32_t near_rows = 5;
  int32_t board_publish_seconds = 60;
  int32_t board_flush_seconds = 60;

  int32_t reward_point_daily_cap = 1500;

  int32_t matching_penalty_seconds = 600;
  int32_t matching_wait_seconds = 60;
  int32_t matching_assent_millis = 11000;
  int32_t matching_transfer_millis = 5500;
  int32_t enter_grace_seconds = 10;
  std::vector<StarPlanetGameRule> games;

  // Oh So Popular (2023390) and Pig Dreamer (2023393) per matched game
  int32_t popular_buff_star_points = 1;
  int32_t pig_dreamer_reward_points = 5;

  std::vector<StarPlanetDailyGoal> daily_goals;
  int32_t exp_gauge_star_points_per_step = 25;
  std::array<int32_t, 4> exp_coupons = {2450096, 2450097, 2450098, 2450099};

  int32_t fortune_single_percent = 23;
  int32_t fortune_all_percent = 8;
  int32_t fortune_autograph_percent = 10;
  int32_t fortune_autograph_star_points = 3;

  int32_t lucky_mark_percent = 30;
  int32_t lucky_mark_blessed_percent = 50;
  int32_t lucky_ticket_minutes = 11;
  std::array<int32_t, 4> lucky_ticket_star_points = {10, 5, 3, 1};

  int32_t world_event_first_hour = 12;
  int32_t world_event_last_hour = 22;
  std::vector<StarPlanetWorldEventSlot> world_events;
  int32_t world_event_invite_seconds = 60;
  int32_t world_event_min_players = 2;
  int32_t world_event_max_players = 100;
  int32_t bingo_draw_seconds = 5;
  int32_t bingo_max_numbers = 50;
  int32_t bingo_winners = 30;
  std::array<int32_t, 3> bingo_star_points = {10, 7, 4};
  int32_t hundred_rps_max_rounds = 15;
  std::array<int32_t, 3> hundred_rps_star_points = {15, 8, 5};
  int32_t photo_op_minutes = 5;
  std::array<int32_t, 4> photo_op_star_points = {1, 2, 3, 4};
  // The first place hat or mask, none at 0
  int32_t world_event_prize_item = 0;

  int32_t trend_shop_max_checks = 8;
  std::vector<StarPlanetTrendItem> trend_shop;
  std::vector<StarPlanetCafeItem> cafe_menu;

  int32_t screen_message_interval_seconds = 600;
  int32_t screen_message_queue = 10;
  int32_t screen_message_show_seconds = 30;

  // data/star_planet/typing_words.txt, lower case, 4-12 letters
  std::vector<std::string> typing_words;

  [[nodiscard]] const StarPlanetGameRule* FindGame(
      constants::StarPlanetMiniGame game) const;
};

// The design's values: what an empty data folder loads
[[nodiscard]] StarPlanetData DefaultStarPlanetData();

using StarPlanetLoadError = util::LoadError;

struct StarPlanetLoadResult {
  std::shared_ptr<const StarPlanetData> info =
      std::make_shared<const StarPlanetData>(DefaultStarPlanetData());
  std::vector<StarPlanetLoadError> errors;
  std::vector<std::string> warnings;
};

[[nodiscard]] std::filesystem::path StarPlanetRootFromEnvironment();
[[nodiscard]] StarPlanetLoadResult LoadStarPlanetInfo(
    const std::filesystem::path& root);

}  // namespace lonems::game::star_planet

#endif  // LONEMS_GAME_STAR_PLANET_STAR_PLANET_DATA_H_
