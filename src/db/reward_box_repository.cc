#include "db/reward_box_repository.h"

#include <cstdint>
#include <expected>
#include <optional>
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

Result<bool> RewardBoxItemExists(Connection& connection, const uint32_t sn) {
  return QueryScalar<uint32_t>(connection, StatementId::kSelectRewardBoxItemSn,
                               sn)
      .transform([](const std::optional<uint32_t> found_sn) {
        return found_sn.has_value();
      });
}

Result<uint32_t> InsertRewardBoxRow(Connection& connection,
                                    const RewardBoxRow& row) {
  Statement& insert = connection.statement(StatementId::kInsertRewardBoxItem);
  if (auto status =
          insert.Execute(row.character_id, row.type, row.item_id,
                         row.item_count, row.maple_point, row.meso, row.exp,
                         row.date_start, row.date_end, row.description);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  return static_cast<uint32_t>(insert.insert_id());
}

}  // namespace

Result<std::vector<RewardBoxRow>> LoadRewardBox(Connection& connection,
                                                const uint32_t character_id,
                                                const int64_t now,
                                                const uint32_t limit) {
  if (auto status =
          connection.statement(StatementId::kDeleteExpiredRewardBoxItems)
              .Execute(character_id, now);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  auto rows = connection.statement(StatementId::kSelectRewardBoxItems)
                  .Query(character_id, now, now, limit);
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
    result.push_back(row);
  }
}

Result<uint32_t> InsertRewardBoxItem(Connection& connection,
                                     const RewardBoxRow& row,
                                     RewardBoxWriteAttempt& attempt) {
  if (attempt.inserted_sn) {
    auto exists = RewardBoxItemExists(connection, *attempt.inserted_sn);
    if (!exists) {
      return std::unexpected(std::move(exists.error()));
    }
    if (*exists) {
      return *attempt.inserted_sn;
    }
  }
  // The sn is known before COMMIT, so a retry can tell whether it landed
  return connection.Transaction([&] -> Result<uint32_t> {
    auto sn = InsertRewardBoxRow(connection, row);
    if (sn) {
      attempt.inserted_sn = *sn;
    }
    return sn;
  });
}

Result<bool> StoreDojangRankingGift(Connection& connection,
                                    const RewardBoxRow& row, const int32_t week,
                                    const uint32_t place) {
  return connection.Transaction([&] -> Result<bool> {
    {
      auto rows = connection.statement(StatementId::kSelectDojangGiftForUpdate)
                      .Query(row.character_id, week, place);
      if (!rows) {
        return std::unexpected(std::move(rows.error()));
      }
      uint8_t claimed = 0;
      auto found = rows->Next(claimed);
      if (!found || !*found || claimed != 0) {
        return found;
      }
    }
    if (auto sn = InsertRewardBoxRow(connection, row); !sn) {
      return std::unexpected(std::move(sn.error()));
    }
    if (auto status = connection.statement(StatementId::kSetDojangGiftClaimed)
                          .Execute(row.character_id, week);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    return true;
  });
}

Status RestoreRewardBoxItem(Connection& connection, const RewardBoxRow& row) {
  auto status = connection.statement(StatementId::kRestoreRewardBoxItem)
                    .Execute(row.sn, row.character_id, row.type, row.item_id,
                             row.item_count, row.maple_point, row.meso, row.exp,
                             row.date_start, row.date_end, row.description);
  if (!status && status.error().IsDuplicateKey()) {
    return {};
  }
  return status;
}

Result<bool> ClaimRewardBoxItem(Connection& connection, const RewardBoxRow& row,
                                const uint32_t account_id, const int64_t now,
                                RewardBoxWriteAttempt& attempt) {
  bool claimed = false;
  auto result = connection.Transaction([&] -> Status {
    Statement& remove = connection.statement(StatementId::kDeleteRewardBoxItem);
    if (auto status = remove.Execute(row.sn, row.character_id); !status) {
      return status;
    }
    // A retry after a lost COMMIT ack finds gone the row it deleted itself
    claimed = remove.affected_rows() == 1 || attempt.deleted;
    attempt.deleted = claimed;
    if (!claimed || row.maple_point <= 0) {
      return {};
    }
    return InsertCashCharge(
        connection,
        CashCharge{.account_id = account_id,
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
