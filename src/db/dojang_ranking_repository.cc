#include "db/dojang_ranking_repository.h"

#include <expected>
#include <utility>

namespace lonems::db {

namespace {

Result<std::vector<DojangRankingRow>> ReadDojangWeeks(Connection& connection,
                                                      const uint8_t world_id,
                                                      const int32_t first,
                                                      const int32_t last) {
  auto rows = connection.statement(StatementId::kSelectDojangRankings)
                  .Query(world_id, first, last);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  std::vector<DojangRankingRow> result;
  if (auto status = ReadAll(*rows, result); !status) {
    return std::unexpected(std::move(status.error()));
  }
  return result;
}

Status FinalizeDojangPlaces(Connection& connection, const uint8_t world_id,
                            const int32_t week) {
  if (auto status = connection.statement(StatementId::kFreezeDojangPlaces)
                        .Execute(world_id, week, world_id, week);
      !status) {
    return status;
  }
  return connection.statement(StatementId::kDeleteOldDojangRankings)
      .Execute(world_id, week);
}

}  // namespace

Result<DojangRankingRows> LoadDojangRankings(Connection& connection,
                                             const uint8_t world_id,
                                             const int32_t calendar_week) {
  DojangRankingRows result;
  {
    auto rows = connection.statement(StatementId::kSelectDojangWeekOffset)
                    .Query(world_id);
    if (!rows) {
      return std::unexpected(std::move(rows.error()));
    }
    if (auto found = rows->Next(result.week_offset); !found) {
      return std::unexpected(std::move(found.error()));
    }
  }
  const int32_t week = calendar_week + result.week_offset;
  if (auto status = connection.Transaction(
          [&] { return FinalizeDojangPlaces(connection, world_id, week - 1); });
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  auto rows = ReadDojangWeeks(connection, world_id, week - 1, week);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  result.rankings = std::move(*rows);
  return result;
}

Status UpsertDojangRanking(Connection& connection, const uint8_t world_id,
                           const DojangRankingRow& row) {
  return connection.statement(StatementId::kUpsertDojangRanking)
      .Execute(world_id, row.week, row.character_id, row.best_seconds,
               row.cleared_at);
}

Result<std::vector<DojangRankingRow>> ResetDojangWeek(
    Connection& connection, const uint8_t world_id, const int32_t previous_week,
    const int32_t offset) {
  auto reset = connection.Transaction([&] -> Status {
    if (auto status = connection.statement(StatementId::kUpsertDojangWeekOffset)
                          .Execute(world_id, offset);
        !status) {
      return status;
    }
    return FinalizeDojangPlaces(connection, world_id, previous_week);
  });
  if (!reset) {
    return std::unexpected(std::move(reset.error()));
  }
  return ReadDojangWeeks(connection, world_id, previous_week, previous_week);
}

}  // namespace lonems::db
