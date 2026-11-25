#ifndef LONEMS_DB_DOJANG_RANKING_REPOSITORY_H_
#define LONEMS_DB_DOJANG_RANKING_REPOSITORY_H_

#include <cstdint>
#include <tuple>
#include <vector>

#include "db/connection.h"
#include "util/fixed_string.h"

namespace lonems::db {

struct DojangRankingRow {
  int32_t week = 0;
  uint32_t character_id = 0;
  FixedString<13> name;
  uint32_t best_seconds = 0;
  int64_t cleared_at = 0;
  uint32_t final_place = 0;

  LONEMS_COLUMNS(week, character_id, name, best_seconds, cleared_at,
                 final_place)
};

struct DojangRankingRows {
  int32_t week_offset = 0;
  std::vector<DojangRankingRow> rankings;
};

[[nodiscard]] Result<DojangRankingRows> LoadDojangRankings(
    Connection& connection, uint8_t world_id, int32_t calendar_week);
[[nodiscard]] Status UpsertDojangRanking(Connection& connection,
                                         uint8_t world_id,
                                         const DojangRankingRow& row);
[[nodiscard]] Result<std::vector<DojangRankingRow>> ResetDojangWeek(
    Connection& connection, uint8_t world_id, int32_t previous_week,
    int32_t offset);

}  // namespace lonems::db

#endif  // LONEMS_DB_DOJANG_RANKING_REPOSITORY_H_
