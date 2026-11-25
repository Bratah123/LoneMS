#include "db/star_planet_repository.h"

#include <expected>
#include <optional>
#include <string_view>
#include <utility>

namespace lonems::db {

Result<StarPlanetBoardRows> LoadStarPlanetBoard(Connection& connection,
                                                const uint8_t world_id) {
  StarPlanetBoardRows result;
  auto round = QueryOne<StarPlanetRoundRow>(
      connection, StatementId::kSelectStarPlanetRound, world_id);
  if (!round) {
    return std::unexpected(std::move(round.error()));
  }
  result.round = *round;
  auto members = QueryRows<StarPlanetMemberRow>(
      connection, StatementId::kSelectStarPlanetMembers, world_id);
  if (!members) {
    return std::unexpected(std::move(members.error()));
  }
  result.members = std::move(*members);
  auto scores = QueryRows<StarPlanetGameScoreRow>(
      connection, StatementId::kSelectStarPlanetGameScores, world_id);
  if (!scores) {
    return std::unexpected(std::move(scores.error()));
  }
  result.scores = std::move(*scores);
  auto shining = QueryRows<StarPlanetShiningStarRow>(
      connection, StatementId::kSelectStarPlanetShiningStars, world_id);
  if (!shining) {
    return std::unexpected(std::move(shining.error()));
  }
  result.shining_stars = std::move(*shining);
  return result;
}

Status UpsertStarPlanetRound(Connection& connection, const uint8_t world_id,
                             const StarPlanetRoundRow& round) {
  return connection.statement(StatementId::kUpsertStarPlanetRound)
      .Execute(world_id, round.round_id, round.ends_at);
}

Status UpsertStarPlanetMember(Connection& connection, const uint8_t world_id,
                              const StarPlanetMemberRow& row) {
  return connection.statement(StatementId::kUpsertStarPlanetMember)
      .Execute(row.character_id, world_id, row.star_point, row.round_star_point,
               row.packed_look);
}

Status UpsertStarPlanetGameScore(Connection& connection, const uint8_t world_id,
                                 const StarPlanetGameScoreRow& row) {
  return connection.statement(StatementId::kUpsertStarPlanetGameScore)
      .Execute(row.character_id, row.game_id, world_id, row.score);
}

Status ApplyStarPlanetRoundChange(
    Connection& connection, const uint8_t world_id,
    const StarPlanetRoundRow& round,
    const std::span<const StarPlanetSettledMember> members,
    const std::span<const StarPlanetShiningStarRow> shining_stars) {
  return connection.Transaction([&] -> Status {
    for (const StarPlanetSettledMember& member : members) {
      if (auto status =
              connection.statement(StatementId::kSettleStarPlanetMember)
                  .Execute(member.star_point, member.character_id);
          !status) {
        return status;
      }
    }
    if (auto status =
            connection.statement(StatementId::kDeleteStarPlanetGameScores)
                .Execute(world_id);
        !status) {
      return status;
    }
    if (auto status =
            connection.statement(StatementId::kDeleteStarPlanetShiningStars)
                .Execute(world_id);
        !status) {
      return status;
    }
    for (const StarPlanetShiningStarRow& row : shining_stars) {
      if (auto status =
              connection.statement(StatementId::kInsertStarPlanetShiningStar)
                  .Execute(row.character_id, world_id, row.round_id,
                           row.notice_type, row.notice_rank);
          !status) {
        return status;
      }
    }
    return UpsertStarPlanetRound(connection, world_id, round);
  });
}

Result<AccountStarPlanetRow> LoadAccountStarPlanet(Connection& connection,
                                                   const uint32_t account_id,
                                                   const uint8_t world_id) {
  auto row = QueryOne<AccountStarPlanetRow>(
      connection, StatementId::kSelectAccountStarPlanet, account_id, world_id);
  if (!row) {
    return std::unexpected(std::move(row.error()));
  }
  return row->value_or(AccountStarPlanetRow{});
}

Status UpsertAccountStarPlanet(Connection& connection,
                               const uint32_t account_id,
                               const uint8_t world_id,
                               const AccountStarPlanetRow& row) {
  return connection.statement(StatementId::kUpsertAccountStarPlanet)
      .Execute(account_id, world_id, row.reward_day, row.reward_point);
}

Result<std::vector<StarFriendRow>> LoadStarFriends(
    Connection& connection, const uint32_t character_id) {
  return QueryRows<StarFriendRow>(connection, StatementId::kSelectStarFriends,
                                  character_id);
}

Result<std::optional<StarFriendTargetRow>> FindStarFriendTarget(
    Connection& connection, const std::string_view name) {
  return QueryOne<StarFriendTargetRow>(
      connection, StatementId::kSelectStarFriendTarget, name);
}

Result<int32_t> CountStarFriends(Connection& connection,
                                 const uint32_t character_id,
                                 const uint8_t flag) {
  auto count = QueryScalar<int64_t>(connection, StatementId::kCountStarFriends,
                                    character_id, flag);
  if (!count) {
    return std::unexpected(std::move(count.error()));
  }
  return static_cast<int32_t>(count->value_or(0));
}

Status UpsertStarFriend(Connection& connection, const uint32_t character_id,
                        const uint32_t friend_id, const uint8_t flag) {
  return connection.statement(StatementId::kUpsertStarFriend)
      .Execute(character_id, friend_id, flag);
}

Status DeleteStarFriend(Connection& connection, const uint32_t character_id,
                        const uint32_t friend_id) {
  return connection.statement(StatementId::kDeleteStarFriend)
      .Execute(character_id, friend_id);
}

Result<std::vector<StarFriendPointRow>> LoadStarFriendPoints(
    Connection& connection, const uint32_t character_id, const uint8_t flag) {
  return QueryRows<StarFriendPointRow>(
      connection, StatementId::kSelectStarFriendPoints, character_id, flag);
}

}  // namespace lonems::db
