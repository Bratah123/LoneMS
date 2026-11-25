#include "game/star_planet/star_planet_data.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <toml++/toml.hpp>
#include <utility>
#include <vector>

#include "game/inventory/inventory.h"
#include "game/item/item.h"
#include "util/toml_reader.h"
#include "wz/item_info.h"

namespace lonems::game::star_planet {

namespace {

using constants::StarPlanetMiniGame;
using StarPlanetReader = util::TomlReader<StarPlanetLoadError>;

constexpr std::string_view kStarPlanetDataFile = "star_planet.toml";
constexpr std::string_view kTypingWordsFile = "typing_words.txt";
constexpr int64_t kStarPlanetMaxItemId = 9'999'999;
constexpr int64_t kStarPlanetMaxAmount = 1'000'000;
constexpr int64_t kStarPlanetMaxScore = 1'000'000'000'000;
constexpr int64_t kStarPlanetMaxSeconds = 86'400;
constexpr int64_t kStarPlanetMaxPrice = std::numeric_limits<int32_t>::max();
constexpr size_t kTypingWordMinLength = 4;
constexpr size_t kTypingWordMaxLength = 12;
constexpr int32_t kPercentAll = 100;
// The four single fortunes of Section 7.5 share the roll with "all four"
constexpr int32_t kSingleFortuneCount = 4;
// User session state holds at most this many Trend Shop items (design 7.8)
constexpr int64_t kTrendShopMaxChecksLimit = 8;
constexpr int64_t kLastWorldEventKind = 3;
constexpr int64_t kLastDailyGoalTier = 5;

struct StarPlanetIntKey {
  std::string_view key;
  int32_t StarPlanetData::* member;
  int64_t min;
  int64_t max;
};

constexpr std::array kStarPlanetIntKeys = {
    StarPlanetIntKey{.key = "round_weekday",
                     .member = &StarPlanetData::round_weekday,
                     .min = 0,
                     .max = 6},
    StarPlanetIntKey{.key = "round_hour",
                     .member = &StarPlanetData::round_hour,
                     .min = 0,
                     .max = 23},
    StarPlanetIntKey{.key = "shining_star_star_point_ranks",
                     .member = &StarPlanetData::shining_star_star_point_ranks,
                     .min = 0,
                     .max = 1000},
    StarPlanetIntKey{.key = "shining_star_game_ranks",
                     .member = &StarPlanetData::shining_star_game_ranks,
                     .min = 0,
                     .max = 1000},
    StarPlanetIntKey{.key = "ranker_list_size",
                     .member = &StarPlanetData::ranker_list_size,
                     .min = 1,
                     .max = 1000},
    StarPlanetIntKey{.key = "near_rows",
                     .member = &StarPlanetData::near_rows,
                     .min = 0,
                     .max = 50},
    StarPlanetIntKey{.key = "board_publish_seconds",
                     .member = &StarPlanetData::board_publish_seconds,
                     .min = 1,
                     .max = 3600},
    StarPlanetIntKey{.key = "board_flush_seconds",
                     .member = &StarPlanetData::board_flush_seconds,
                     .min = 1,
                     .max = 3600},
    StarPlanetIntKey{.key = "reward_point_daily_cap",
                     .member = &StarPlanetData::reward_point_daily_cap,
                     .min = 0,
                     .max = kStarPlanetMaxAmount},
    StarPlanetIntKey{.key = "matching_penalty_seconds",
                     .member = &StarPlanetData::matching_penalty_seconds,
                     .min = 0,
                     .max = kStarPlanetMaxSeconds},
    StarPlanetIntKey{.key = "matching_wait_seconds",
                     .member = &StarPlanetData::matching_wait_seconds,
                     .min = 0,
                     .max = 3600},
    StarPlanetIntKey{.key = "matching_assent_millis",
                     .member = &StarPlanetData::matching_assent_millis,
                     .min = 1000,
                     .max = 60'000},
    StarPlanetIntKey{.key = "matching_transfer_millis",
                     .member = &StarPlanetData::matching_transfer_millis,
                     .min = 1000,
                     .max = 60'000},
    StarPlanetIntKey{.key = "enter_grace_seconds",
                     .member = &StarPlanetData::enter_grace_seconds,
                     .min = 1,
                     .max = 600},
    StarPlanetIntKey{.key = "popular_buff_star_points",
                     .member = &StarPlanetData::popular_buff_star_points,
                     .min = 0,
                     .max = 100},
    StarPlanetIntKey{.key = "pig_dreamer_reward_points",
                     .member = &StarPlanetData::pig_dreamer_reward_points,
                     .min = 0,
                     .max = 1000},
    StarPlanetIntKey{.key = "exp_gauge_star_points_per_step",
                     .member = &StarPlanetData::exp_gauge_star_points_per_step,
                     .min = 1,
                     .max = 1000},
    StarPlanetIntKey{.key = "fortune_single_percent",
                     .member = &StarPlanetData::fortune_single_percent,
                     .min = 0,
                     .max = kPercentAll},
    StarPlanetIntKey{.key = "fortune_all_percent",
                     .member = &StarPlanetData::fortune_all_percent,
                     .min = 0,
                     .max = kPercentAll},
    StarPlanetIntKey{.key = "fortune_autograph_percent",
                     .member = &StarPlanetData::fortune_autograph_percent,
                     .min = 0,
                     .max = kPercentAll},
    StarPlanetIntKey{.key = "fortune_autograph_star_points",
                     .member = &StarPlanetData::fortune_autograph_star_points,
                     .min = 0,
                     .max = 100},
    StarPlanetIntKey{.key = "lucky_mark_percent",
                     .member = &StarPlanetData::lucky_mark_percent,
                     .min = 0,
                     .max = kPercentAll},
    StarPlanetIntKey{.key = "lucky_mark_blessed_percent",
                     .member = &StarPlanetData::lucky_mark_blessed_percent,
                     .min = 0,
                     .max = kPercentAll},
    StarPlanetIntKey{.key = "lucky_ticket_minutes",
                     .member = &StarPlanetData::lucky_ticket_minutes,
                     .min = 1,
                     .max = 60},
    StarPlanetIntKey{.key = "world_event_first_hour",
                     .member = &StarPlanetData::world_event_first_hour,
                     .min = 0,
                     .max = 23},
    StarPlanetIntKey{.key = "world_event_last_hour",
                     .member = &StarPlanetData::world_event_last_hour,
                     .min = 0,
                     .max = 23},
    StarPlanetIntKey{.key = "world_event_invite_seconds",
                     .member = &StarPlanetData::world_event_invite_seconds,
                     .min = 0,
                     .max = 3600},
    StarPlanetIntKey{.key = "world_event_min_players",
                     .member = &StarPlanetData::world_event_min_players,
                     .min = 1,
                     .max = 1000},
    StarPlanetIntKey{.key = "world_event_max_players",
                     .member = &StarPlanetData::world_event_max_players,
                     .min = 1,
                     .max = 1000},
    StarPlanetIntKey{.key = "bingo_draw_seconds",
                     .member = &StarPlanetData::bingo_draw_seconds,
                     .min = 1,
                     .max = 60},
    StarPlanetIntKey{.key = "bingo_max_numbers",
                     .member = &StarPlanetData::bingo_max_numbers,
                     .min = 1,
                     .max = 75},
    StarPlanetIntKey{.key = "bingo_winners",
                     .member = &StarPlanetData::bingo_winners,
                     .min = 1,
                     .max = 1000},
    StarPlanetIntKey{.key = "hundred_rps_max_rounds",
                     .member = &StarPlanetData::hundred_rps_max_rounds,
                     .min = 1,
                     .max = 100},
    StarPlanetIntKey{.key = "photo_op_minutes",
                     .member = &StarPlanetData::photo_op_minutes,
                     .min = 1,
                     .max = 60},
    StarPlanetIntKey{.key = "trend_shop_max_checks",
                     .member = &StarPlanetData::trend_shop_max_checks,
                     .min = 0,
                     .max = kTrendShopMaxChecksLimit},
    StarPlanetIntKey{.key = "screen_message_interval_seconds",
                     .member = &StarPlanetData::screen_message_interval_seconds,
                     .min = 0,
                     .max = kStarPlanetMaxSeconds},
    StarPlanetIntKey{.key = "screen_message_queue",
                     .member = &StarPlanetData::screen_message_queue,
                     .min = 0,
                     .max = 100},
    StarPlanetIntKey{.key = "screen_message_show_seconds",
                     .member = &StarPlanetData::screen_message_show_seconds,
                     .min = 1,
                     .max = 600},
};

constexpr std::array<std::string_view, 11> kStarPlanetTableKeys = {
    "world_event_prize_item",
    "exp_coupons",
    "lucky_ticket_star_points",
    "bingo_star_points",
    "hundred_rps_star_points",
    "photo_op_star_points",
    "game",
    "daily_goal",
    "world_event",
    "trend_shop",
    "cafe"};

constexpr std::array<std::string_view, 12> kStarPlanetGameKeys = {
    "game",
    "min_users",
    "max_users",
    "party_min_users",
    "party_max_users",
    "reward_points",
    "star_points",
    "rank_points",
    "score_reward_threshold",
    "score_reward_points",
    "score_star_point_base",
    "score_star_point_step"};
constexpr std::array<std::string_view, 6> kStarPlanetGoalKeys = {
    "tier", "quest", "kind", "count", "reward_points", "star_points"};
constexpr std::array<std::string_view, 2> kStarPlanetEventKeys = {"kind",
                                                                  "minute"};
constexpr std::array<std::string_view, 2> kStarPlanetCafeKeys = {"item",
                                                                 "price"};
constexpr std::string_view kGoalKindPlay = "play";
constexpr std::string_view kGoalKindWin = "win";

[[nodiscard]] StarPlanetGameRule PlacedGame(
    const StarPlanetMiniGame game, const int32_t min_users,
    const int32_t max_users, const int32_t party_min,
    const std::array<int32_t, kStarPlanetMaxPlaces>& reward_points,
    const std::array<int32_t, kStarPlanetMaxPlaces>& star_points) {
  return {.game = game,
          .min_users = min_users,
          .max_users = max_users,
          .party_min_users = party_min,
          .party_max_users = party_min == 0 ? 0 : max_users,
          .reward_points = reward_points,
          .star_points = star_points,
          .rank_points = {3, 2, 1, 0, 0}};
}

[[nodiscard]] std::string StarPlanetDataPath(
    const std::filesystem::path& path) {
  return path.generic_string();
}

[[nodiscard]] std::vector<std::string_view> StarPlanetTopLevelKeys() {
  std::vector<std::string_view> keys;
  keys.reserve(kStarPlanetIntKeys.size() + kStarPlanetTableKeys.size());
  for (const StarPlanetIntKey& key : kStarPlanetIntKeys) {
    keys.push_back(key.key);
  }
  keys.insert(keys.end(), kStarPlanetTableKeys.begin(),
              kStarPlanetTableKeys.end());
  return keys;
}

[[nodiscard]] bool IsKnownItem(const int64_t item_id) {
  return wz::ItemInfo::Get().GetItem(static_cast<int32_t>(item_id)) != nullptr;
}

std::optional<int32_t> ReadItemId(StarPlanetReader& reader,
                                  const toml::node& node,
                                  const std::string_view key) {
  const std::optional<int64_t> value = node.value_exact<int64_t>();
  if (!value || *value <= 0 || *value > kStarPlanetMaxItemId) {
    reader.Error(node, key, "must be an item id");
    return std::nullopt;
  }
  if (!IsKnownItem(*value)) {
    reader.Error(node, key, std::format("item {} is not in WZ", *value));
    return std::nullopt;
  }
  return static_cast<int32_t>(*value);
}

// At most N integers, entries left out keep their values
template <size_t N>
void ReadIntArray(StarPlanetReader& reader, const toml::table& table,
                  const std::string_view key, std::array<int32_t, N>& out,
                  const int64_t min, const int64_t max) {
  const toml::node* node = table.get(key);
  if (node == nullptr) {
    return;
  }
  const toml::array* values = node->as_array();
  if (values == nullptr || values->size() > N) {
    reader.Error(*node, key,
                 std::format("must be an array of at most {} integers", N));
    return;
  }
  for (size_t i = 0; i < values->size(); ++i) {
    const toml::node& element = *values->get(i);
    const std::optional<int64_t> value = element.value_exact<int64_t>();
    if (!value || *value < min || *value > max) {
      reader.Error(element, key,
                   std::format("entries must be integers in {}..{}", min, max));
      continue;
    }
    out[i] = static_cast<int32_t>(*value);
  }
}

template <size_t N>
void ReadItemArray(StarPlanetReader& reader, const toml::table& table,
                   const std::string_view key, std::array<int32_t, N>& out) {
  const toml::node* node = table.get(key);
  if (node == nullptr) {
    return;
  }
  const toml::array* values = node->as_array();
  if (values == nullptr || values->size() != N) {
    reader.Error(*node, key, std::format("must be an array of {} item ids", N));
    return;
  }
  for (size_t i = 0; i < N; ++i) {
    if (const std::optional<int32_t> item =
            ReadItemId(reader, *values->get(i), key)) {
      out[i] = *item;
    }
  }
}

template <typename T>
void SetIfRead(StarPlanetReader& reader, const toml::table& table,
               const std::string_view key, T& out, const int64_t min,
               const int64_t max) {
  if (const std::optional<int64_t> value = reader.Int(table, key, min, max)) {
    out = static_cast<T>(*value);
  }
}

// Each table is a list of tables, anything else is one error
const toml::array* TableList(StarPlanetReader& reader, const toml::table& root,
                             const std::string_view key) {
  const toml::node* node = root.get(key);
  if (node == nullptr) {
    return nullptr;
  }
  const toml::array* list = node->as_array();
  if (list == nullptr || !list->is_array_of_tables()) {
    reader.Error(*node, key,
                 std::format("must be a list of tables, like [[{}]]", key));
    return nullptr;
  }
  return list;
}

void LoadGames(StarPlanetReader& reader, const toml::table& root,
               StarPlanetData& data) {
  const toml::array* list = TableList(reader, root, "game");
  if (list == nullptr) {
    return;
  }
  std::vector<StarPlanetMiniGame> seen;
  for (const toml::node& node : *list) {
    const toml::table& table = *node.as_table();
    reader.CheckKeys(table, kStarPlanetGameKeys, "[[game]]");
    const std::optional<int64_t> id = reader.RequiredInt(
        table, "game", 1, std::numeric_limits<uint8_t>::max());
    if (!id) {
      continue;
    }
    const std::optional<StarPlanetMiniGame> game =
        constants::ToStarPlanetMiniGame(static_cast<int32_t>(*id));
    if (!game) {
      reader.Error(table, "game",
                   std::format("{} is not a Star Planet game (1-6, 9)", *id));
      continue;
    }
    if (std::ranges::contains(seen, *game)) {
      reader.Error(table, "game", std::format("game {} is listed twice", *id));
      continue;
    }
    seen.push_back(*game);
    auto rule = std::ranges::find(data.games, *game, &StarPlanetGameRule::game);
    if (rule == data.games.end()) {
      data.games.push_back(StarPlanetGameRule{.game = *game});
      rule = std::prev(data.games.end());
    }
    const auto max_places = static_cast<int64_t>(kStarPlanetMaxPlaces);
    SetIfRead(reader, table, "min_users", rule->min_users, 1, max_places);
    SetIfRead(reader, table, "max_users", rule->max_users, 1, max_places);
    SetIfRead(reader, table, "party_min_users", rule->party_min_users, 0,
              max_places);
    SetIfRead(reader, table, "party_max_users", rule->party_max_users, 0,
              max_places);
    ReadIntArray(reader, table, "reward_points", rule->reward_points, 0,
                 kStarPlanetMaxAmount);
    ReadIntArray(reader, table, "star_points", rule->star_points, 0,
                 kStarPlanetMaxAmount);
    ReadIntArray(reader, table, "rank_points", rule->rank_points, 0,
                 kStarPlanetMaxAmount);
    SetIfRead(reader, table, "score_reward_threshold",
              rule->score_reward_threshold, 0, kStarPlanetMaxScore);
    SetIfRead(reader, table, "score_reward_points", rule->score_reward_points,
              0, kStarPlanetMaxAmount);
    SetIfRead(reader, table, "score_star_point_base",
              rule->score_star_point_base, 0, kStarPlanetMaxScore);
    SetIfRead(reader, table, "score_star_point_step",
              rule->score_star_point_step, 0, kStarPlanetMaxScore);
    if (rule->min_users > rule->max_users) {
      reader.Error(table, "min_users", "must not be above max_users");
    }
    if (rule->party_min_users > rule->party_max_users) {
      reader.Error(table, "party_min_users",
                   "must not be above party_max_users");
    }
  }
}

void LoadDailyGoals(StarPlanetReader& reader, const toml::table& root,
                    StarPlanetData& data) {
  const toml::array* list = TableList(reader, root, "daily_goal");
  if (list == nullptr) {
    return;
  }
  for (const toml::node& node : *list) {
    const toml::table& table = *node.as_table();
    reader.CheckKeys(table, kStarPlanetGoalKeys, "[[daily_goal]]");
    const std::optional<int64_t> tier =
        reader.RequiredInt(table, "tier", 1, kLastDailyGoalTier);
    if (!tier) {
      continue;
    }
    auto goal = std::ranges::find(data.daily_goals, static_cast<int32_t>(*tier),
                                  &StarPlanetDailyGoal::tier);
    if (goal == data.daily_goals.end()) {
      data.daily_goals.push_back(
          StarPlanetDailyGoal{.tier = static_cast<int32_t>(*tier)});
      goal = std::prev(data.daily_goals.end());
    }
    SetIfRead(reader, table, "quest", goal->quest_id, 1,
              std::numeric_limits<uint16_t>::max());
    if (const std::optional<std::string> kind = reader.String(table, "kind")) {
      if (*kind == kGoalKindPlay) {
        goal->kind = StarPlanetGoalKind::kPlay;
      } else if (*kind == kGoalKindWin) {
        goal->kind = StarPlanetGoalKind::kWin;
      } else {
        reader.Error(*table.get("kind"), "kind", R"(must be "play" or "win")");
      }
    }
    SetIfRead(reader, table, "count", goal->count, 1, kStarPlanetMaxAmount);
    SetIfRead(reader, table, "reward_points", goal->reward_points, 0,
              kStarPlanetMaxAmount);
    SetIfRead(reader, table, "star_points", goal->star_points, 0,
              kStarPlanetMaxAmount);
  }
  std::ranges::sort(data.daily_goals, {}, &StarPlanetDailyGoal::tier);
}

void LoadWorldEvents(StarPlanetReader& reader, const toml::table& root,
                     StarPlanetData& data) {
  const toml::array* list = TableList(reader, root, "world_event");
  if (list == nullptr) {
    return;
  }
  data.world_events.clear();
  for (const toml::node& node : *list) {
    const toml::table& table = *node.as_table();
    reader.CheckKeys(table, kStarPlanetEventKeys, "[[world_event]]");
    const std::optional<int64_t> kind =
        reader.RequiredInt(table, "kind", 0, kLastWorldEventKind);
    const std::optional<int64_t> minute =
        reader.RequiredInt(table, "minute", 0, 59);
    if (!kind || !minute) {
      continue;
    }
    if (std::ranges::contains(data.world_events, static_cast<int32_t>(*minute),
                              &StarPlanetWorldEventSlot::minute)) {
      reader.Error(table, "minute",
                   std::format("two world events start at minute {}", *minute));
      continue;
    }
    data.world_events.push_back({.kind = static_cast<int32_t>(*kind),
                                 .minute = static_cast<int32_t>(*minute)});
  }
  std::ranges::sort(data.world_events, {}, &StarPlanetWorldEventSlot::minute);
}

void LoadTrendShop(StarPlanetReader& reader, const toml::table& root,
                   StarPlanetData& data) {
  const toml::node* node = root.get("trend_shop");
  if (node == nullptr) {
    return;
  }
  const toml::array* values = node->as_array();
  if (values == nullptr) {
    reader.Error(*node, "trend_shop", "must be an array of item ids");
    return;
  }
  data.trend_shop.clear();
  for (const toml::node& element : *values) {
    const std::optional<int32_t> item =
        ReadItemId(reader, element, "trend_shop");
    if (!item) {
      continue;
    }
    if (item::GetInventoryType(*item) != inventory::InventoryType::kEquip) {
      reader.Error(element, "trend_shop",
                   std::format("item {} is not an equip", *item));
      continue;
    }
    if (std::ranges::contains(data.trend_shop, *item,
                              &StarPlanetTrendItem::item_id)) {
      reader.Error(element, "trend_shop",
                   std::format("item {} is listed twice", *item));
      continue;
    }
    data.trend_shop.push_back({.item_id = *item});
  }
}

void LoadCafe(StarPlanetReader& reader, const toml::table& root,
              StarPlanetData& data) {
  const toml::array* list = TableList(reader, root, "cafe");
  if (list == nullptr) {
    return;
  }
  data.cafe_menu.clear();
  for (const toml::node& node : *list) {
    const toml::table& table = *node.as_table();
    reader.CheckKeys(table, kStarPlanetCafeKeys, "[[cafe]]");
    const toml::node* item_node = table.get("item");
    const std::optional<int64_t> price =
        reader.RequiredInt(table, "price", 1, kStarPlanetMaxPrice);
    if (item_node == nullptr) {
      reader.Error(table, "item", "item is required");
      continue;
    }
    const std::optional<int32_t> item = ReadItemId(reader, *item_node, "item");
    if (item && price) {
      data.cafe_menu.push_back(
          {.item_id = *item, .price = static_cast<int32_t>(*price)});
    }
  }
}

void CheckStarPlanetData(StarPlanetReader& reader, const toml::table& root,
                         const StarPlanetData& data) {
  if (data.world_event_first_hour > data.world_event_last_hour) {
    reader.Error(root, "world_event_first_hour",
                 "must not be after world_event_last_hour");
  }
  if (data.world_event_min_players > data.world_event_max_players) {
    reader.Error(root, "world_event_min_players",
                 "must not be above world_event_max_players");
  }
  if (data.fortune_single_percent * kSingleFortuneCount +
          data.fortune_all_percent >
      kPercentAll) {
    reader.Error(root, "fortune_single_percent",
                 "four single fortunes and fortune_all_percent pass 100");
  }
}

void LoadDataFile(StarPlanetReader& reader, const toml::table& root,
                  StarPlanetData& data) {
  const std::vector<std::string_view> keys = StarPlanetTopLevelKeys();
  reader.CheckKeys(root, keys, "star_planet.toml");
  for (const StarPlanetIntKey& key : kStarPlanetIntKeys) {
    SetIfRead(reader, root, key.key, data.*key.member, key.min, key.max);
  }
  if (const toml::node* prize = root.get("world_event_prize_item")) {
    const std::optional<int64_t> zero = prize->value_exact<int64_t>();
    if (zero && *zero == 0) {
      data.world_event_prize_item = 0;
    } else if (const std::optional<int32_t> item =
                   ReadItemId(reader, *prize, "world_event_prize_item")) {
      data.world_event_prize_item = *item;
    }
  }
  ReadItemArray(reader, root, "exp_coupons", data.exp_coupons);
  ReadIntArray(reader, root, "lucky_ticket_star_points",
               data.lucky_ticket_star_points, 0, kStarPlanetMaxAmount);
  ReadIntArray(reader, root, "bingo_star_points", data.bingo_star_points, 0,
               kStarPlanetMaxAmount);
  ReadIntArray(reader, root, "hundred_rps_star_points",
               data.hundred_rps_star_points, 0, kStarPlanetMaxAmount);
  ReadIntArray(reader, root, "photo_op_star_points", data.photo_op_star_points,
               0, kStarPlanetMaxAmount);
  LoadGames(reader, root, data);
  LoadDailyGoals(reader, root, data);
  LoadWorldEvents(reader, root, data);
  LoadTrendShop(reader, root, data);
  LoadCafe(reader, root, data);
  CheckStarPlanetData(reader, root, data);
}

[[nodiscard]] bool IsTypingWord(const std::string_view word) {
  return word.size() >= kTypingWordMinLength &&
         word.size() <= kTypingWordMaxLength &&
         std::ranges::all_of(word,
                             [](const char c) { return c >= 'a' && c <= 'z'; });
}

void LoadTypingWords(const std::filesystem::path& file,
                     StarPlanetLoadResult& result, StarPlanetData& data) {
  const std::string path = StarPlanetDataPath(file);
  std::ifstream input(file);
  if (!input) {
    result.errors.push_back({.path = path,
                             .line = 0,
                             .key = "",
                             .message = "the typing word file does not exist"});
    return;
  }
  data.typing_words.clear();
  std::string line;
  int32_t line_number = 0;
  while (std::getline(input, line)) {
    ++line_number;
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    if (line.empty()) {
      continue;
    }
    if (!IsTypingWord(line)) {
      result.errors.push_back(
          {.path = path,
           .line = line_number,
           .key = line,
           .message = std::format("a word is {} to {} lower-case letters",
                                  kTypingWordMinLength, kTypingWordMaxLength)});
      continue;
    }
    data.typing_words.push_back(line);
  }
  std::ranges::sort(data.typing_words);
  const auto duplicates = std::ranges::unique(data.typing_words);
  if (!duplicates.empty()) {
    result.warnings.push_back(
        std::format("{}: {} duplicate words dropped", path, duplicates.size()));
    data.typing_words.erase(duplicates.begin(), duplicates.end());
  }
  if (data.typing_words.empty()) {
    result.errors.push_back({.path = path,
                             .line = 0,
                             .key = "",
                             .message = "the typing word file has no word"});
  }
}

}  // namespace

const StarPlanetGameRule* StarPlanetData::FindGame(
    const StarPlanetMiniGame game) const {
  const auto found = std::ranges::find(games, game, &StarPlanetGameRule::game);
  return found != games.end() ? &*found : nullptr;
}

StarPlanetData DefaultStarPlanetData() {
  StarPlanetData data;
  data.games = {
      PlacedGame(StarPlanetMiniGame::kOneCard, 4, 4, 2, {60, 54, 48, 40, 0},
                 {12, 11, 10, 8, 0}),
      PlacedGame(StarPlanetMiniGame::kMayhemTyping, 3, 3, 2, {50, 40, 30, 0, 0},
                 {10, 8, 6, 0, 0}),
      PlacedGame(StarPlanetMiniGame::kYut, 2, 2, 0, {60, 40, 0, 0, 0},
                 {12, 8, 0, 0, 0}),
      PlacedGame(StarPlanetMiniGame::kMonsteropoly, 3, 3, 3, {60, 50, 40, 0, 0},
                 {12, 10, 8, 0, 0}),
      StarPlanetGameRule{.game = StarPlanetMiniGame::kSpeedRps,
                         .min_users = 1,
                         .max_users = 1,
                         .score_reward_threshold = 101,
                         .score_reward_points = 10,
                         .score_star_point_base = 100,
                         .score_star_point_step = 100},
      StarPlanetGameRule{.game = StarPlanetMiniGame::kAttackTyping,
                         .min_users = 1,
                         .max_users = 1,
                         .score_reward_threshold = 501,
                         .score_reward_points = 10,
                         .score_star_point_base = 500,
                         .score_star_point_step = 0},
      PlacedGame(StarPlanetMiniGame::kStarStep, 2, 5, 0, {60, 54, 48, 40, 30},
                 {12, 11, 10, 8, 6}),
  };
  data.daily_goals = {
      {.tier = 1,
       .quest_id = 43110,
       .kind = StarPlanetGoalKind::kPlay,
       .count = 1,
       .reward_points = 50,
       .star_points = 10},
      {.tier = 2,
       .quest_id = 43210,
       .kind = StarPlanetGoalKind::kPlay,
       .count = 5,
       .reward_points = 70,
       .star_points = 10},
      {.tier = 3,
       .quest_id = 43310,
       .kind = StarPlanetGoalKind::kWin,
       .count = 1,
       .reward_points = 80,
       .star_points = 10},
      {.tier = 4,
       .quest_id = 43410,
       .kind = StarPlanetGoalKind::kPlay,
       .count = 10,
       .reward_points = 100,
       .star_points = 15},
      {.tier = 5,
       .quest_id = 43510,
       .kind = StarPlanetGoalKind::kWin,
       .count = 5,
       .reward_points = 150,
       .star_points = 15},
  };
  data.world_events = {{.kind = 1, .minute = 0},
                       {.kind = 2, .minute = 20},
                       {.kind = 0, .minute = 30},
                       {.kind = 3, .minute = 40}};
  return data;
}

std::filesystem::path StarPlanetRootFromEnvironment() {
  return util::DataPathFromEnvironment("LONEMS_STAR_PLANET_DIR", "star_planet");
}

StarPlanetLoadResult LoadStarPlanetInfo(const std::filesystem::path& root) {
  StarPlanetLoadResult result;
  std::error_code error;
  if (!std::filesystem::is_directory(root, error)) {
    result.errors.push_back(
        {.path = StarPlanetDataPath(root),
         .line = 0,
         .key = "",
         .message = "the star planet folder does not exist"});
    return result;
  }
  StarPlanetData data = DefaultStarPlanetData();
  const std::filesystem::path file = root / kStarPlanetDataFile;
  StarPlanetReader reader(StarPlanetDataPath(file), result.errors,
                          result.warnings);
  if (!std::filesystem::is_regular_file(file, error)) {
    reader.Error(0, "", "the star planet data file does not exist");
  } else {
    toml::parse_result parsed = toml::parse_file(StarPlanetDataPath(file));
    if (!parsed) {
      reader.Error(parsed.error().source(), "", parsed.error().description());
    } else {
      LoadDataFile(reader, parsed.table(), data);
    }
  }
  LoadTypingWords(root / kTypingWordsFile, result, data);
  if (result.errors.empty()) {
    result.info = std::make_shared<const StarPlanetData>(std::move(data));
  }
  return result;
}

}  // namespace lonems::game::star_planet
