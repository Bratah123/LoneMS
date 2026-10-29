#include "db/pending_money_repository.h"

#include <cstdint>
#include <expected>
#include <utility>
#include <vector>

#include "db/connection.h"
#include "db/statements.h"

namespace lonems::db {

Status InsertPendingMoney(Connection& connection, const PendingMoneyRow& row) {
  return connection.statement(StatementId::kInsertPendingMoney)
      .Execute(row.character_id, row.request_id,
               static_cast<uint8_t>(row.source), row.money, row.created_at);
}

Result<bool> HasPendingMoney(Connection& connection,
                             const uint32_t character_id,
                             const uint64_t request_id) {
  auto rows = connection.statement(StatementId::kSelectPendingMoney)
                  .Query(character_id, request_id);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  int64_t money = 0;
  auto found = rows->Next(money);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  return *found;
}

Status ApplyPendingMoney(Connection& connection, const uint32_t character_id,
                         const int64_t max_money) {
  return connection.Transaction([&] -> Status {
    int64_t money = 0;
    uint64_t save_seq = 0;
    {
      auto character =
          connection.statement(StatementId::kSelectCharacterMoneyForUpdate)
              .Query(character_id);
      if (!character) {
        return std::unexpected(std::move(character.error()));
      }
      auto found = character->Next(money, save_seq);
      if (!found) {
        return std::unexpected(std::move(found.error()));
      }
      if (!*found) {
        return {};
      }
    }
    struct Debt {
      uint64_t request_id = 0;
      int64_t money = 0;
    };
    std::vector<Debt> debts;
    {
      auto rows =
          connection.statement(StatementId::kSelectPendingMoneyByCharacter)
              .Query(character_id);
      if (!rows) {
        return std::unexpected(std::move(rows.error()));
      }
      for (;;) {
        Debt debt;
        auto next = rows->Next(debt.request_id, debt.money);
        if (!next) {
          return std::unexpected(std::move(next.error()));
        }
        if (!*next) {
          break;
        }
        debts.push_back(debt);
      }
    }
    if (debts.empty()) {
      return {};
    }
    const int64_t before = money;
    for (const Debt& debt : debts) {
      const bool fee_saved = debt.request_id <= save_seq;
      if (fee_saved && (debt.money < 0 || money > max_money - debt.money)) {
        continue;
      }
      if (fee_saved) {
        money += debt.money;
      }
      if (auto status =
              DeletePendingMoney(connection, character_id, debt.request_id);
          !status) {
        return status;
      }
    }
    if (money == before) {
      return {};
    }
    return connection.statement(StatementId::kUpdateCharacterMoney)
        .Execute(money, character_id);
  });
}

Status DeletePendingMoney(Connection& connection, const uint32_t character_id,
                          const uint64_t request_id) {
  return connection.statement(StatementId::kDeletePendingMoney)
      .Execute(character_id, request_id);
}

}  // namespace lonems::db
