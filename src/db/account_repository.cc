#include "db/account_repository.h"

#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>
#include <utility>

#include "db/connection.h"
#include "db/statements.h"

namespace lonems::db {

Result<std::optional<Account>> FindAccountByName(Connection& connection,
                                                 const std::string_view name) {
  auto rows =
      connection.statement(StatementId::kSelectAccountByName).Query(name);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  Account account;
  auto found = rows->NextRow(account);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  if (!*found) {
    return std::nullopt;
  }
  return account;
}

Result<uint32_t> CreateAccount(Connection& connection,
                               const std::string_view name,
                               const std::string_view password_hash,
                               const int64_t created_at) {
  Statement& statement = connection.statement(StatementId::kInsertAccount);
  if (auto status = statement.Execute(name, password_hash, created_at);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  return static_cast<uint32_t>(statement.insert_id());
}

Status UpdateAccountLastLogin(Connection& connection, const uint32_t account_id,
                              const std::string_view ip,
                              const int64_t login_at) {
  return connection.statement(StatementId::kUpdateAccountLastLogin)
      .Execute(ip, login_at, account_id);
}

Status UpdateAccountGender(Connection& connection, const uint32_t account_id,
                           const uint8_t gender) {
  return connection.statement(StatementId::kUpdateAccountGender)
      .Execute(gender, account_id);
}

Status UpdateAccountPinHash(Connection& connection, const uint32_t account_id,
                            const std::string_view pin_hash) {
  return connection.statement(StatementId::kUpdateAccountPinHash)
      .Execute(pin_hash, account_id);
}

Status UpdateAccountBlock(Connection& connection, const uint32_t account_id,
                          const uint8_t block_reason,
                          const int64_t block_expire) {
  return connection.statement(StatementId::kUpdateAccountBlock)
      .Execute(block_reason, block_expire, account_id);
}

Status UpdateAccountPicHash(Connection& connection, const uint32_t account_id,
                            const std::string_view pic_hash) {
  return connection.statement(StatementId::kUpdateAccountPicHash)
      .Execute(pic_hash, account_id);
}

}  // namespace lonems::db
