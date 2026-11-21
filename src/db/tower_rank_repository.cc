#include "db/tower_rank_repository.h"

#include <expected>
#include <utility>

namespace lonems::db {

Result<TowerRankData> LoadTowerRank(Connection& connection,
                                    const uint8_t world_id) {
  TowerRankData result;
  auto rankings = QueryRows<TowerRankingRow>(
      connection, StatementId::kSelectTowerRankings, world_id);
  if (!rankings) {
    return std::unexpected(std::move(rankings.error()));
  }
  result.rankings = std::move(*rankings);
  auto firsts = QueryRows<TowerWorldFirstRow>(
      connection, StatementId::kSelectTowerWorldFirsts, world_id);
  if (!firsts) {
    return std::unexpected(std::move(firsts.error()));
  }
  result.world_firsts = std::move(*firsts);
  return result;
}

Status WriteTowerRank(Connection& connection, const uint8_t world_id,
                      const TowerRankWrite& write) {
  if (write.reset) {
    if (auto status = connection.statement(StatementId::kDeleteTowerRankings)
                          .Execute(world_id);
        !status) {
      return status;
    }
  }
  for (const uint32_t character_id : write.deleted) {
    if (auto status = connection.statement(StatementId::kDeleteTowerRanking)
                          .Execute(world_id, character_id);
        !status) {
      return status;
    }
  }
  for (const TowerRankingRow& row : write.rows) {
    if (auto status =
            connection.statement(StatementId::kUpsertTowerRanking)
                .Execute(world_id, row.character_id, row.account_id, row.name,
                         row.floor, row.time_sec, row.recorded_at);
        !status && !status.error().IsNoReferencedRow()) {
      return status;
    }
  }
  return {};
}

Result<bool> InsertTowerWorldFirst(Connection& connection,
                                   const uint8_t world_id,
                                   const TowerWorldFirstRow& row) {
  if (auto status = connection.statement(StatementId::kInsertTowerWorldFirst)
                        .Execute(world_id, row.kind, row.character_id, row.name,
                                 row.recorded_at);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  auto stored = QueryRows<TowerWorldFirstRow>(
      connection, StatementId::kSelectTowerWorldFirst, world_id, row.kind);
  if (!stored) {
    return std::unexpected(std::move(stored.error()));
  }
  return !stored->empty() && stored->front().character_id == row.character_id &&
         stored->front().recorded_at == row.recorded_at;
}

}  // namespace lonems::db
