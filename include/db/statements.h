#ifndef LONEMS_DB_STATEMENTS_H_
#define LONEMS_DB_STATEMENTS_H_

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::db {

inline constexpr uint32_t kSchemaVersion = 1;

enum class StatementId : uint16_t {
  kSelectSchemaVersion,
  kSelectAccountByName,
  kInsertAccount,
  kUpdateAccountLastLogin,
  kCount,
};

inline constexpr size_t kStatementCount =
    static_cast<size_t>(StatementId::kCount);

[[nodiscard]] std::string_view StatementSql(StatementId id);

}  // namespace lonems::db

#endif  // LONEMS_DB_STATEMENTS_H_
