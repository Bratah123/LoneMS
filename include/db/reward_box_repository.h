#ifndef LONEMS_DB_REWARD_BOX_REPOSITORY_H_
#define LONEMS_DB_REWARD_BOX_REPOSITORY_H_

#include <cstddef>
#include <cstdint>
#include <tuple>
#include <vector>

#include "db/connection.h"
#include "util/fixed_string.h"

namespace lonems::db {

// reward_box_items.description
inline constexpr size_t kRewardBoxDescriptionLength = 255;

// One reward_box_items row. character_id 0 is any character of the account
struct RewardBoxRow {
  uint32_t sn = 0;
  uint32_t account_id = 0;
  uint8_t world_id = 0;
  uint32_t character_id = 0;
  uint8_t type = 0;
  int32_t item_id = 0;
  int32_t item_count = 0;
  int32_t maple_point = 0;
  int32_t meso = 0;
  int32_t exp = 0;
  int64_t date_start = 0;
  int64_t date_end = 0;
  FixedString<kRewardBoxDescriptionLength> description;

  auto Columns() {
    return std::tie(sn, character_id, type, item_id, item_count, maple_point,
                    meso, exp, date_start, date_end, description);
  }
};

// The rows one character may claim now, by sn, at most limit
[[nodiscard]] Result<std::vector<RewardBoxRow>> LoadRewardBox(
    Connection& connection, uint32_t account_id, uint8_t world_id,
    uint32_t character_id, int64_t now, uint32_t limit);

// Returns the new row's sn
[[nodiscard]] Result<uint32_t> InsertRewardBoxItem(Connection& connection,
                                                   const RewardBoxRow& row);

// Puts a claimed row back with its sn. A row already there is left as is
[[nodiscard]] Status RestoreRewardBoxItem(Connection& connection,
                                          const RewardBoxRow& row);

// Deletes the row, false if gone. Its maple_point becomes a cash charge
[[nodiscard]] Result<bool> ClaimRewardBoxItem(Connection& connection,
                                              const RewardBoxRow& row,
                                              int64_t now);

}  // namespace lonems::db

#endif  // LONEMS_DB_REWARD_BOX_REPOSITORY_H_
