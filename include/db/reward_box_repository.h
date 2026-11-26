#ifndef LONEMS_DB_REWARD_BOX_REPOSITORY_H_
#define LONEMS_DB_REWARD_BOX_REPOSITORY_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <tuple>
#include <vector>

#include "db/connection.h"
#include "util/fixed_string.h"

namespace lonems::db {

// reward_box_items.description
inline constexpr size_t kRewardBoxDescriptionLength = 255;

// One reward_box_items row, owned by one character
struct RewardBoxRow {
  uint32_t sn = 0;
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

  LONEMS_COLUMNS(sn, character_id, type, item_id, item_count, maple_point, meso,
                 exp, date_start, date_end, description)
};

// What an earlier try wrote before its COMMIT ack was lost, kept across retries
struct RewardBoxWriteAttempt {
  std::optional<uint32_t> inserted_sn;
  bool deleted = false;
};

// Deletes the character's expired rows, then returns the ones it may claim now
[[nodiscard]] Result<std::vector<RewardBoxRow>> LoadRewardBox(
    Connection& connection, uint32_t character_id, int64_t now, uint32_t limit);

// The new sn. Run inside the Connection::Transaction that owns the change
[[nodiscard]] Result<uint32_t> InsertRewardBoxRow(Connection& connection,
                                                  const RewardBoxRow& row);

// The new sn, once per attempt. A missing character is IsNoReferencedRow
[[nodiscard]] Result<uint32_t> InsertRewardBoxItem(
    Connection& connection, const RewardBoxRow& row,
    RewardBoxWriteAttempt& attempt);

[[nodiscard]] Result<bool> StoreDojangRankingGift(Connection& connection,
                                                  const RewardBoxRow& row,
                                                  int32_t week, uint32_t place);

// Puts a claimed row back with its sn. A row already there is left as is
[[nodiscard]] Status RestoreRewardBoxItem(Connection& connection,
                                          const RewardBoxRow& row);

// Deletes the row, false if gone. Its maple_point becomes the account's charge
[[nodiscard]] Result<bool> ClaimRewardBoxItem(Connection& connection,
                                              const RewardBoxRow& row,
                                              uint32_t account_id, int64_t now,
                                              RewardBoxWriteAttempt& attempt);

}  // namespace lonems::db

#endif  // LONEMS_DB_REWARD_BOX_REPOSITORY_H_
