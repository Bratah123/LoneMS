#ifndef LONEMS_DB_ACCOUNT_REPOSITORY_H_
#define LONEMS_DB_ACCOUNT_REPOSITORY_H_

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "client/client_identity.h"
#include "db/account_rows.h"
#include "db/connection.h"

namespace lonems::db {

[[nodiscard]] Result<std::vector<AccountService>> LoadAccountServices(
    Connection& connection, uint32_t account_id);

[[nodiscard]] Result<std::optional<Account>> FindAccountByName(
    Connection& connection, std::string_view name);

[[nodiscard]] Result<uint32_t> CreateAccount(Connection& connection,
                                             std::string_view name,
                                             std::string_view password_hash,
                                             int64_t created_at);

[[nodiscard]] Status UpdateAccountLastLogin(
    Connection& connection, uint32_t account_id, std::string_view ip,
    int64_t login_at, const client::MachineId& machine_id);

[[nodiscard]] Status UpdateAccountGender(Connection& connection,
                                         uint32_t account_id, uint8_t gender);

[[nodiscard]] Status UpdateAccountPinHash(Connection& connection,
                                          uint32_t account_id,
                                          std::string_view pin_hash);

[[nodiscard]] Status UpdateAccountPicHash(Connection& connection,
                                          uint32_t account_id,
                                          std::string_view pic_hash);

// A ban or an unban, written at once. Reason 0 lifts the block
[[nodiscard]] Status UpdateAccountBlock(Connection& connection,
                                        uint32_t account_id,
                                        uint8_t block_reason,
                                        int64_t block_expire);

// Null until a login of the account has recorded one
[[nodiscard]] Result<std::optional<client::MachineId>> FindAccountLastMachineId(
    Connection& connection, uint32_t account_id);

[[nodiscard]] Result<std::vector<uint32_t>> FindAccountsByLastMachineId(
    Connection& connection, const client::MachineId& machine_id,
    uint32_t limit);

[[nodiscard]] Result<std::optional<MachineBlock>> FindActiveMachineBlock(
    Connection& connection, const client::MachineId& machine_id, int64_t now);

[[nodiscard]] Status UpsertMachineBlock(Connection& connection,
                                        const client::MachineId& machine_id,
                                        const MachineBlock& block,
                                        uint32_t account_id,
                                        int64_t blocked_at);

// Covers blocks written through the account and the one on its last machine
[[nodiscard]] Result<uint64_t> DeleteMachineBlocksOfAccount(
    Connection& connection, uint32_t account_id);

[[nodiscard]] Result<uint64_t> CountActiveMachineBlocksOfAccount(
    Connection& connection, uint32_t account_id, int64_t now);

}  // namespace lonems::db

#endif  // LONEMS_DB_ACCOUNT_REPOSITORY_H_
