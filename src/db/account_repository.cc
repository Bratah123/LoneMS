#include "db/account_repository.h"

#include <algorithm>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "client/client_identity.h"
#include "db/connection.h"
#include "db/statements.h"

namespace lonems::db {

Result<std::vector<AccountService>> LoadAccountServices(
    Connection& connection, const uint32_t account_id) {
  return QueryRows<AccountService>(
      connection, StatementId::kSelectAccountServices, account_id);
}

Result<std::optional<Account>> FindAccountByName(Connection& connection,
                                                 const std::string_view name) {
  return QueryOne<Account>(connection, StatementId::kSelectAccountByName, name);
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
                              const std::string_view ip, const int64_t login_at,
                              const client::MachineId& machine_id) {
  return connection.statement(StatementId::kUpdateAccountLastLogin)
      .Execute(ip, login_at, std::span<const uint8_t>(machine_id), account_id);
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

Result<std::optional<client::MachineId>> FindAccountLastMachineId(
    Connection& connection, const uint32_t account_id) {
  auto stored = QueryScalar<FixedBytes<client::kMachineIdLength>>(
      connection, StatementId::kSelectAccountLastMachineId, account_id);
  if (!stored) {
    return std::unexpected(std::move(stored.error()));
  }
  if (!*stored || (*stored)->view().size() != client::kMachineIdLength) {
    return std::nullopt;
  }
  client::MachineId machine_id{};
  std::ranges::copy((*stored)->view(), machine_id.begin());
  return machine_id;
}

Result<std::vector<uint32_t>> FindAccountsByLastMachineId(
    Connection& connection, const client::MachineId& machine_id,
    const uint32_t limit) {
  auto rows = connection.statement(StatementId::kSelectAccountsByLastMachineId)
                  .Query(std::span<const uint8_t>(machine_id), limit);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  std::vector<uint32_t> account_ids;
  while (true) {
    uint32_t account_id = 0;
    auto found = rows->Next(account_id);
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
    if (!*found) {
      return account_ids;
    }
    account_ids.push_back(account_id);
  }
}

Result<std::optional<MachineBlock>> FindActiveMachineBlock(
    Connection& connection, const client::MachineId& machine_id,
    const int64_t now) {
  return QueryOne<MachineBlock>(connection,
                                StatementId::kSelectActiveMachineBlock,
                                std::span<const uint8_t>(machine_id), now);
}

Status UpsertMachineBlock(Connection& connection,
                          const client::MachineId& machine_id,
                          const MachineBlock& block, const uint32_t account_id,
                          const int64_t blocked_at) {
  return connection.statement(StatementId::kUpsertMachineBlock)
      .Execute(std::span<const uint8_t>(machine_id), block.block_reason,
               block.block_expire, account_id, blocked_at);
}

Result<uint64_t> DeleteMachineBlocksOfAccount(Connection& connection,
                                              const uint32_t account_id) {
  Statement& statement =
      connection.statement(StatementId::kDeleteMachineBlocksOfAccount);
  if (auto status = statement.Execute(account_id, account_id); !status) {
    return std::unexpected(std::move(status.error()));
  }
  return statement.affected_rows();
}

Result<uint64_t> CountActiveMachineBlocksOfAccount(Connection& connection,
                                                   const uint32_t account_id,
                                                   const int64_t now) {
  auto count = QueryScalar<int64_t>(
      connection, StatementId::kCountActiveMachineBlocksOfAccount, account_id,
      account_id, now);
  if (!count) {
    return std::unexpected(std::move(count.error()));
  }
  return static_cast<uint64_t>(count->value_or(0));
}

}  // namespace lonems::db
