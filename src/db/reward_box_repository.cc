#include "db/reward_box_repository.h"

#include <cstdint>
#include <expected>
#include <string_view>
#include <utility>
#include <vector>

#include "db/account_repository.h"
#include "db/cash_shop_repository.h"
#include "db/connection.h"
#include "db/statements.h"

namespace lonems::db {

namespace {

// cash_charges.source of a claimed Maple Point reward, request_id is its sn
constexpr std::string_view kRewardBoxChargeSource = "reward_box";

}  // namespace

Result<std::vector<RewardBoxRow>> LoadRewardBox(
    Connection& connection, const uint32_t account_id, const uint8_t world_id,
    const uint32_t character_id, const int64_t now, const uint32_t limit) {
  auto rows = connection.statement(StatementId::kSelectRewardBoxItems)
                  .Query(account_id, world_id, character_id, now, now, limit);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  std::vector<RewardBoxRow> result;
  for (;;) {
    RewardBoxRow row;
    auto found = rows->NextRow(row);
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
    if (!*found) {
      return result;
    }
    row.account_id = account_id;
    row.world_id = world_id;
    result.push_back(row);
  }
}

Result<uint32_t> InsertRewardBoxItem(Connection& connection,
                                     const RewardBoxRow& row) {
  Statement& insert = connection.statement(StatementId::kInsertRewardBoxItem);
  if (auto status = insert.Execute(
          row.account_id, row.world_id, row.character_id, row.type, row.item_id,
          row.item_count, row.maple_point, row.meso, row.exp, row.date_start,
          row.date_end, row.description);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  return static_cast<uint32_t>(insert.insert_id());
}

Status RestoreRewardBoxItem(Connection& connection, const RewardBoxRow& row) {
  auto status = connection.statement(StatementId::kRestoreRewardBoxItem)
                    .Execute(row.sn, row.account_id, row.world_id,
                             row.character_id, row.type, row.item_id,
                             row.item_count, row.maple_point, row.meso, row.exp,
                             row.date_start, row.date_end, row.description);
  if (!status && status.error().IsDuplicateKey()) {
    return {};
  }
  return status;
}

Result<bool> ClaimRewardBoxItem(Connection& connection, const RewardBoxRow& row,
                                const int64_t now) {
  bool claimed = false;
  auto result = connection.Transaction([&] -> Status {
    Statement& remove = connection.statement(StatementId::kDeleteRewardBoxItem);
    if (auto status = remove.Execute(row.sn, row.account_id); !status) {
      return status;
    }
    claimed = remove.affected_rows() == 1;
    if (!claimed || row.maple_point <= 0) {
      return {};
    }
    return InsertCashCharge(
        connection,
        CashCharge{.account_id = row.account_id,
                   .currency = CashCurrency::kMaplePoint,
                   .amount = row.maple_point,
                   .source = kRewardBoxChargeSource,
                   .request_id = static_cast<int64_t>(row.sn)},
        now);
  });
  if (!result) {
    return std::unexpected(std::move(result.error()));
  }
  return claimed;
}

}  // namespace lonems::db
