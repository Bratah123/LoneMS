#ifndef LONEMS_DB_STAR_PLANET_REPOSITORY_H_
#define LONEMS_DB_STAR_PLANET_REPOSITORY_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <vector>

#include "db/connection.h"

namespace lonems::db {

// PackedCharacterLook, the Electronic Display's 24 byte look
inline constexpr size_t kStarPlanetPackedLookLength = 24;

struct StarPlanetRoundRow {
  int32_t round_id = 0;
  int64_t ends_at = 0;

  auto Columns() { return std::tie(round_id, ends_at); }
};

struct StarPlanetMemberRow {
  uint32_t character_id = 0;
  FixedString<13> name;
  int32_t star_point = 0;
  int32_t round_star_point = 0;
  FixedBytes<kStarPlanetPackedLookLength> packed_look;

  auto Columns() {
    return std::tie(character_id, name, star_point, round_star_point,
                    packed_look);
  }
};

struct StarPlanetGameScoreRow {
  uint32_t character_id = 0;
  uint8_t game_id = 0;
  int32_t score = 0;

  auto Columns() { return std::tie(character_id, game_id, score); }
};

struct StarPlanetShiningStarRow {
  uint32_t character_id = 0;
  int32_t round_id = 0;
  int32_t notice_type = 0;
  int32_t notice_rank = 0;

  auto Columns() {
    return std::tie(character_id, round_id, notice_type, notice_rank);
  }
};

struct StarPlanetBoardRows {
  std::optional<StarPlanetRoundRow> round;
  std::vector<StarPlanetMemberRow> members;
  std::vector<StarPlanetGameScoreRow> scores;
  std::vector<StarPlanetShiningStarRow> shining_stars;
};

// A member's Star Point after the round's settlement
struct StarPlanetSettledMember {
  uint32_t character_id = 0;
  int32_t star_point = 0;
};

struct AccountStarPlanetRow {
  int32_t reward_day = 0;
  int32_t reward_point = 0;

  auto Columns() { return std::tie(reward_day, reward_point); }
};

struct StarFriendRow {
  uint32_t friend_id = 0;
  uint32_t friend_account_id = 0;
  FixedString<13> name;
  uint8_t flag = 0;

  auto Columns() { return std::tie(friend_id, friend_account_id, name, flag); }
};

struct StarFriendTargetRow {
  uint32_t character_id = 0;
  uint32_t account_id = 0;
  uint8_t world_id = 0;
  FixedString<13> name;
  uint8_t grade_code = 0;

  auto Columns() {
    return std::tie(character_id, account_id, world_id, name, grade_code);
  }
};

// One game of a friend, game_id 0 when the friend has no game row
struct StarFriendPointRow {
  uint32_t friend_id = 0;
  int32_t star_point = 0;
  uint8_t game_id = 0;
  int64_t high_score = 0;

  auto Columns() {
    return std::tie(friend_id, star_point, game_id, high_score);
  }
};

[[nodiscard]] Result<StarPlanetBoardRows> LoadStarPlanetBoard(
    Connection& connection, uint8_t world_id);
[[nodiscard]] Status UpsertStarPlanetRound(Connection& connection,
                                           uint8_t world_id,
                                           const StarPlanetRoundRow& round);
[[nodiscard]] Status UpsertStarPlanetMember(Connection& connection,
                                            uint8_t world_id,
                                            const StarPlanetMemberRow& row);
[[nodiscard]] Status UpsertStarPlanetGameScore(
    Connection& connection, uint8_t world_id,
    const StarPlanetGameScoreRow& row);
// One transaction: settled points, scores cleared, stars and round set
[[nodiscard]] Status ApplyStarPlanetRoundChange(
    Connection& connection, uint8_t world_id, const StarPlanetRoundRow& round,
    std::span<const StarPlanetSettledMember> members,
    std::span<const StarPlanetShiningStarRow> shining_stars);

[[nodiscard]] Result<AccountStarPlanetRow> LoadAccountStarPlanet(
    Connection& connection, uint32_t account_id, uint8_t world_id);
[[nodiscard]] Status UpsertAccountStarPlanet(Connection& connection,
                                             uint32_t account_id,
                                             uint8_t world_id,
                                             const AccountStarPlanetRow& row);

[[nodiscard]] Result<std::vector<StarFriendRow>> LoadStarFriends(
    Connection& connection, uint32_t character_id);
[[nodiscard]] Result<std::optional<StarFriendTargetRow>> FindStarFriendTarget(
    Connection& connection, std::string_view name);
[[nodiscard]] Result<int32_t> CountStarFriends(Connection& connection,
                                               uint32_t character_id,
                                               uint8_t flag);
[[nodiscard]] Status UpsertStarFriend(Connection& connection,
                                      uint32_t character_id, uint32_t friend_id,
                                      uint8_t flag);
[[nodiscard]] Status DeleteStarFriend(Connection& connection,
                                      uint32_t character_id,
                                      uint32_t friend_id);
[[nodiscard]] Result<std::vector<StarFriendPointRow>> LoadStarFriendPoints(
    Connection& connection, uint32_t character_id, uint8_t flag);

}  // namespace lonems::db

#endif  // LONEMS_DB_STAR_PLANET_REPOSITORY_H_
