#ifndef LONEMS_DB_TOWER_RANK_REPOSITORY_H_
#define LONEMS_DB_TOWER_RANK_REPOSITORY_H_

#include <cstdint>
#include <vector>

#include "db/character_repository.h"
#include "db/connection.h"

namespace lonems::db {

struct TowerRankingRow {
  uint32_t character_id = 0;
  uint32_t account_id = 0;
  FixedString<kCharacterNameLength> name;
  uint8_t floor = 0;
  uint32_t time_sec = 0;
  int64_t recorded_at = 0;

  LONEMS_COLUMNS(character_id, account_id, name, floor, time_sec, recorded_at)
};

struct TowerWorldFirstRow {
  uint8_t kind = 0;
  uint32_t character_id = 0;
  FixedString<kCharacterNameLength> name;
  int64_t recorded_at = 0;

  LONEMS_COLUMNS(kind, character_id, name, recorded_at)
};

struct TowerRankData {
  std::vector<TowerRankingRow> rankings;
  std::vector<TowerWorldFirstRow> world_firsts;
};

// What one flush writes: a reset first, then the deletes, then the upserts
struct TowerRankWrite {
  bool reset = false;
  std::vector<uint32_t> deleted;
  std::vector<TowerRankingRow> rows;
};

// Rankings sorted as the board shows them: floor desc, time asc, record asc
[[nodiscard]] Result<TowerRankData> LoadTowerRank(Connection& connection,
                                                  uint8_t world_id);
// Rows of characters deleted meanwhile are skipped
[[nodiscard]] Status WriteTowerRank(Connection& connection, uint8_t world_id,
                                    const TowerRankWrite& write);
// True only when this row is the one stored, which a retried insert keeps
[[nodiscard]] Result<bool> InsertTowerWorldFirst(Connection& connection,
                                                 uint8_t world_id,
                                                 const TowerWorldFirstRow& row);

}  // namespace lonems::db

#endif  // LONEMS_DB_TOWER_RANK_REPOSITORY_H_
