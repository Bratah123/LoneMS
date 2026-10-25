#include "db/statements.h"

#include <array>
#include <cstddef>
#include <string_view>

namespace lonems::db {

namespace {

struct StatementDefinition {
  StatementId id;
  std::string_view sql;
};

constexpr std::array<StatementDefinition, kStatementCount> kStatements{{
    {.id = StatementId::kSelectSchemaVersion,
     .sql = "SELECT version FROM schema_version WHERE id = 1"},
    {.id = StatementId::kSelectAccountByName,
     .sql = "SELECT id, name, password_hash, pic_hash, pin_hash, gender, "
            "grade_code, sub_grade_code, vip_grade, country_id, purchase_exp, "
            "reg_stat_id, use_day, login_flag_1340, "
            "character_slots, buy_char_count, rename_count, nx_credit, "
            "nx_prepaid, maple_point, block_reason, "
            "block_expire, chat_block_reason, chat_unblock_at, last_login_at, "
            "created_at FROM accounts WHERE name = "
            "?"},
    {.id = StatementId::kInsertAccount,
     .sql = "INSERT INTO accounts (name, password_hash, created_at) VALUES (?, "
            "?, ?)"},
    {.id = StatementId::kUpdateAccountLastLogin,
     .sql = "UPDATE accounts SET last_login_ip = ?, last_login_at = ? WHERE id "
            "= ?"},
    {.id = StatementId::kUpdateAccountGender,
     .sql = "UPDATE accounts SET gender = ? WHERE id = ?"},
    {.id = StatementId::kUpdateAccountPinHash,
     .sql = "UPDATE accounts SET pin_hash = ? WHERE id = ?"},
}};

constexpr bool StatementsInOrder() {
  for (size_t i = 0; i < kStatements.size(); ++i) {
    if (static_cast<size_t>(kStatements[i].id) != i) {
      return false;
    }
  }
  return true;
}

static_assert(StatementsInOrder(),
              "kStatements must list every StatementId in enum order");

}  // namespace

std::string_view StatementSql(StatementId id) {
  return kStatements[static_cast<size_t>(id)].sql;
}

}  // namespace lonems::db
