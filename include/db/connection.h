#ifndef LONEMS_DB_CONNECTION_H_
#define LONEMS_DB_CONNECTION_H_

#include <mysql.h>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "db/statements.h"
#include "util/fixed_string.h"

namespace lonems::db {

struct DbConfig {
  std::string host = "127.0.0.1";
  uint16_t port = 3306;
  std::string user = "lonems";
  // Dev default. Production must set LONEMS_DB_PASSWORD to a real password
  std::string password = "lonems";
  std::string schema = "lonems";

  [[nodiscard]] static DbConfig FromEnvironment();
};

inline constexpr uint32_t kErrorBindMismatch = 1;
inline constexpr uint32_t kErrorTruncated = 2;
inline constexpr uint32_t kErrorNotConnected = 3;
inline constexpr uint32_t kErrorException = 4;

struct DbError {
  uint32_t code = 0;
  std::string message;

  [[nodiscard]] bool IsConnectionLost() const;
  [[nodiscard]] bool IsRetryable() const;
  [[nodiscard]] bool IsDuplicateKey() const;
  [[nodiscard]] bool IsNoReferencedRow() const;
};

using Status = std::expected<void, DbError>;
template <typename T>
using Result = std::expected<T, DbError>;

using BindLength = std::remove_pointer_t<decltype(MYSQL_BIND::length)>;

static_assert(std::is_same_v<BindLength, util::FixedLength>);

using util::FixedBytes;
using util::FixedString;

namespace internal {

template <typename T>
concept BindableInteger = std::integral<T> && !std::same_as<T, bool>;

template <BindableInteger T>
constexpr enum_field_types IntegerType() {
  if constexpr (sizeof(T) == 1) {
    return MYSQL_TYPE_TINY;
  } else if constexpr (sizeof(T) == 2) {
    return MYSQL_TYPE_SHORT;
  } else if constexpr (sizeof(T) == 4) {
    return MYSQL_TYPE_LONG;
  } else {
    static_assert(sizeof(T) == 8);
    return MYSQL_TYPE_LONGLONG;
  }
}

template <BindableInteger T>
void BindInput(MYSQL_BIND& bind, const T& value) {
  bind.buffer_type = IntegerType<T>();
  bind.buffer = const_cast<T*>(&value);
  bind.is_unsigned = std::is_unsigned_v<T>;
}

inline void BindInput(MYSQL_BIND& bind, std::string_view value) {
  bind.buffer_type = MYSQL_TYPE_STRING;
  bind.buffer = const_cast<char*>(value.data());
  bind.buffer_length = static_cast<BindLength>(value.size());
}

inline void BindInput(MYSQL_BIND& bind, std::span<const uint8_t> value) {
  bind.buffer_type = MYSQL_TYPE_BLOB;
  bind.buffer = const_cast<uint8_t*>(value.data());
  bind.buffer_length = static_cast<BindLength>(value.size());
}

template <size_t N>
void BindInput(MYSQL_BIND& bind, const FixedString<N>& value) {
  BindInput(bind, value.view());
}

template <size_t N>
void BindInput(MYSQL_BIND& bind, const FixedBytes<N>& value) {
  BindInput(bind, value.view());
}

template <BindableInteger T>
void BindRowInput(MYSQL_BIND& bind, const T& value) {
  BindInput(bind, value);
}

template <size_t N>
void BindRowInput(MYSQL_BIND& bind, const FixedString<N>& value) {
  bind.buffer_type = MYSQL_TYPE_STRING;
  bind.buffer = const_cast<char*>(value.buffer.data());
  bind.buffer_length = N;
  bind.length = const_cast<BindLength*>(&value.size);
}

template <size_t N>
void BindRowInput(MYSQL_BIND& bind, const FixedBytes<N>& value) {
  bind.buffer_type = MYSQL_TYPE_BLOB;
  bind.buffer = const_cast<uint8_t*>(value.buffer.data());
  bind.buffer_length = N;
  bind.length = const_cast<BindLength*>(&value.size);
}

template <BindableInteger T>
void BindOutput(MYSQL_BIND& bind, T& value) {
  bind.buffer_type = IntegerType<T>();
  bind.buffer = &value;
  bind.is_unsigned = std::is_unsigned_v<T>;
}

template <size_t N>
void BindOutput(MYSQL_BIND& bind, FixedString<N>& value) {
  bind.buffer_type = MYSQL_TYPE_STRING;
  bind.buffer = value.buffer.data();
  bind.buffer_length = N;
  bind.length = &value.size;
}

template <size_t N>
void BindOutput(MYSQL_BIND& bind, FixedBytes<N>& value) {
  bind.buffer_type = MYSQL_TYPE_BLOB;
  bind.buffer = value.buffer.data();
  bind.buffer_length = N;
  bind.length = &value.size;
}

struct StatementCloser {
  void operator()(MYSQL_STMT* statement) const { mysql_stmt_close(statement); }
};

struct MysqlCloser {
  void operator()(MYSQL* mysql) const { mysql_close(mysql); }
};

[[nodiscard]] DbError StatementError(MYSQL_STMT* statement);
[[nodiscard]] DbError BindMismatch(size_t expected, size_t actual);

}  // namespace internal

template <typename Row>
concept HasColumns = requires(Row& row) { row.Columns(); };

inline constexpr size_t kMaxBulkRows = 512;

class Rows {
 public:
  explicit Rows(MYSQL_STMT* statement) : statement_(statement) {}
  ~Rows() {
    if (statement_ != nullptr) {
      mysql_stmt_free_result(statement_);
    }
  }

  Rows(const Rows&) = delete;
  Rows& operator=(const Rows&) = delete;
  Rows(Rows&& other) noexcept
      : statement_(std::exchange(other.statement_, nullptr)) {}
  Rows& operator=(Rows&&) = delete;

  template <typename... Columns>
  [[nodiscard]] Result<bool> Next(Columns&... columns) {
    const size_t field_count = mysql_stmt_field_count(statement_);
    if (field_count != sizeof...(Columns)) {
      return std::unexpected(
          internal::BindMismatch(field_count, sizeof...(Columns)));
    }
    std::array<MYSQL_BIND, sizeof...(Columns)> binds{};
    size_t index = 0;
    (internal::BindOutput(binds[index++], columns), ...);
    if (mysql_stmt_bind_result(statement_, binds.data()) != 0) {
      return std::unexpected(internal::StatementError(statement_));
    }
    switch (mysql_stmt_fetch(statement_)) {
      case 0:
        return true;
      case MYSQL_NO_DATA:
        return false;
      case MYSQL_DATA_TRUNCATED:
        return std::unexpected(
            DbError{.code = kErrorTruncated,
                    .message = "a column did not fit its buffer"});
      default:
        return std::unexpected(internal::StatementError(statement_));
    }
  }

  template <HasColumns Row>
  [[nodiscard]] Result<bool> NextRow(Row& row) {
    return std::apply(
        [this](auto&... columns) { return this->Next(columns...); },
        row.Columns());
  }

  template <HasColumns Row>
  [[nodiscard]] Status ReadAll(std::vector<Row>& out) {
    Row row{};
    auto row_cols = row.Columns();
    constexpr size_t kColumnCount = std::tuple_size_v<decltype(row_cols)>;
    const size_t field_count = mysql_stmt_field_count(statement_);
    if (field_count != kColumnCount) {
      return std::unexpected(internal::BindMismatch(field_count, kColumnCount));
    }
    if (mysql_stmt_store_result(statement_) != 0) {
      return std::unexpected(internal::StatementError(statement_));
    }
    const uint64_t row_count = mysql_stmt_num_rows(statement_);
    if (row_count == 0) {
      return {};
    }
    out.reserve(out.size() + static_cast<size_t>(row_count));
    Row defaults{};
    const auto default_cols = defaults.Columns();
    std::array<MYSQL_BIND, kColumnCount> binds{};
    std::array<my_bool, kColumnCount> is_null{};
    [&]<size_t... Is>(std::index_sequence<Is...>) {
      ((internal::BindOutput(binds[Is], std::get<Is>(row_cols)),
        binds[Is].is_null = &is_null[Is]),
       ...);
    }(std::make_index_sequence<kColumnCount>{});
    if (mysql_stmt_bind_result(statement_, binds.data()) != 0) {
      return std::unexpected(internal::StatementError(statement_));
    }
    for (;;) {
      switch (mysql_stmt_fetch(statement_)) {
        case 0:
          [&]<size_t... Is>(std::index_sequence<Is...>) {
            ((is_null[Is] != 0
                  ? static_cast<void>(std::get<Is>(row_cols) =
                                          std::get<Is>(default_cols))
                  : static_cast<void>(0)),
             ...);
          }(std::make_index_sequence<kColumnCount>{});
          out.push_back(row);
          break;
        case MYSQL_NO_DATA:
          return {};
        case MYSQL_DATA_TRUNCATED:
          return std::unexpected(
              DbError{.code = kErrorTruncated,
                      .message = "a column did not fit its buffer"});
        default:
          return std::unexpected(internal::StatementError(statement_));
      }
    }
  }

 private:
  MYSQL_STMT* statement_;
};

class Statement {
 public:
  [[nodiscard]] Status Prepare(MYSQL* mysql, std::string_view sql);

  template <typename... Params>
  [[nodiscard]] Status Execute(const Params&... params) {
    if (statement_ == nullptr) {
      return std::unexpected(DbError{.code = kErrorNotConnected,
                                     .message = "statement is not prepared"});
    }
    if (param_count_ != sizeof...(Params)) {
      return std::unexpected(
          internal::BindMismatch(param_count_, sizeof...(Params)));
    }
    if constexpr (sizeof...(Params) > 0) {
      std::array<MYSQL_BIND, sizeof...(Params)> binds{};
      size_t index = 0;
      (internal::BindInput(binds[index++], params), ...);
      if (mysql_stmt_bind_param(statement_.get(), binds.data()) != 0) {
        return std::unexpected(internal::StatementError(statement_.get()));
      }
    }
    if (mysql_stmt_execute(statement_.get()) != 0) {
      return std::unexpected(internal::StatementError(statement_.get()));
    }
    return {};
  }

  template <typename... Params>
  [[nodiscard]] Result<Rows> Query(const Params&... params) {
    if (auto status = Execute(params...); !status) {
      return std::unexpected(std::move(status.error()));
    }
    return Rows(statement_.get());
  }

  template <typename Tuple>
  [[nodiscard]] Status ExecuteTuple(const Tuple& params) {
    return std::apply(
        [this](const auto&... values) { return this->Execute(values...); },
        params);
  }

  // Array binding: row n is read at each bound address + n * sizeof(Row)
  template <HasColumns Row>
  [[nodiscard]] Status ExecuteRows(std::span<const Row> rows) {
    if (rows.empty()) {
      return {};
    }
    if (!bulk_supported_ || rows.size() == 1) {
      for (const Row& row : rows) {
        if (auto status = ExecuteTuple(row.Columns()); !status) {
          return status;
        }
      }
      return {};
    }
    for (size_t first = 0; first < rows.size(); first += kMaxBulkRows) {
      const size_t count = std::min(kMaxBulkRows, rows.size() - first);
      auto status = std::apply(
          [&](const auto&... columns) {
            return ExecuteArray(sizeof(Row), count, columns...);
          },
          rows[first].Columns());
      if (!status) {
        return status;
      }
    }
    return {};
  }

  [[nodiscard]] bool bulk_supported() const { return bulk_supported_; }
  [[nodiscard]] uint64_t affected_rows() const {
    return mysql_stmt_affected_rows(statement_.get());
  }
  [[nodiscard]] uint64_t insert_id() const {
    return mysql_stmt_insert_id(statement_.get());
  }

 private:
  template <typename... Columns>
  [[nodiscard]] Status ExecuteArray(size_t row_size, size_t count,
                                    const Columns&... columns) {
    if (statement_ == nullptr) {
      return std::unexpected(DbError{.code = kErrorNotConnected,
                                     .message = "statement is not prepared"});
    }
    if (param_count_ != sizeof...(Columns)) {
      return std::unexpected(
          internal::BindMismatch(param_count_, sizeof...(Columns)));
    }
    std::array<MYSQL_BIND, sizeof...(Columns)> binds{};
    size_t index = 0;
    (internal::BindRowInput(binds[index++], columns), ...);
    if (auto status = SetArrayBinding(row_size, count); !status) {
      return status;
    }
    Status status;
    if (mysql_stmt_bind_param(statement_.get(), binds.data()) != 0 ||
        mysql_stmt_execute(statement_.get()) != 0) {
      status = std::unexpected(internal::StatementError(statement_.get()));
    }
    if (auto reset = SetArrayBinding(0, 0); !reset && status) {
      return reset;
    }
    return status;
  }

  [[nodiscard]] Status SetArrayBinding(size_t row_size, size_t count);

  std::unique_ptr<MYSQL_STMT, internal::StatementCloser> statement_;
  size_t param_count_ = 0;
  bool bulk_supported_ = false;
};

class Connection {
 public:
  Connection(DbConfig config, bool prepare_statements);

  Connection(const Connection&) = delete;
  Connection& operator=(const Connection&) = delete;
  Connection(Connection&&) = delete;
  Connection& operator=(Connection&&) = delete;
  ~Connection() = default;

  [[nodiscard]] Status Connect();
  void Disconnect();
  [[nodiscard]] bool connected() const { return mysql_ != nullptr; }
  [[nodiscard]] uint64_t thread_id() const;

  [[nodiscard]] Statement& statement(StatementId id) {
    return statements_[std::to_underlying(id)];
  }

  [[nodiscard]] Result<Statement> Prepare(std::string_view sql);
  [[nodiscard]] Status ExecuteText(std::string_view sql);
  [[nodiscard]] Status ExecuteScript(std::string_view sql);

  // Rolls back when the work fails. The server also rolls back on disconnect
  template <typename Work>
  [[nodiscard]] std::invoke_result_t<Work> Transaction(Work&& work) {
    if (auto status = ExecuteText("START TRANSACTION"); !status) {
      return std::unexpected(std::move(status.error()));
    }
    auto result = std::forward<Work>(work)();
    if (!result) {
      std::ignore = ExecuteText("ROLLBACK");
      return result;
    }
    if (auto status = ExecuteText("COMMIT"); !status) {
      return std::unexpected(std::move(status.error()));
    }
    return result;
  }

 private:
  [[nodiscard]] DbError Error() const;
  [[nodiscard]] Status DrainResults();

  DbConfig config_;
  bool prepare_statements_;
  std::unique_ptr<MYSQL, internal::MysqlCloser> mysql_;
  std::array<Statement, kStatementCount> statements_;
};

template <typename Row>
[[nodiscard]] Status ReadAll(Rows& rows, std::vector<Row>& out) {
  return rows.ReadAll(out);
}

template <typename Row, typename... Params>
[[nodiscard]] Result<std::vector<Row>> QueryRows(Connection& connection,
                                                 const StatementId id,
                                                 const Params&... params) {
  auto rows = connection.statement(id).Query(params...);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  std::vector<Row> result;
  if (auto status = rows->ReadAll(result); !status) {
    return std::unexpected(std::move(status.error()));
  }
  return result;
}

// The first row, nullopt when there is none. Its Rows end before the return
template <HasColumns Row, typename... Params>
[[nodiscard]] Result<std::optional<Row>> QueryOne(Connection& connection,
                                                  const StatementId id,
                                                  const Params&... params) {
  auto rows = connection.statement(id).Query(params...);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  Row row{};
  auto found = rows->NextRow(row);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  if (!*found) {
    return std::nullopt;
  }
  return row;
}

// The first column of the first row, nullopt when there is no row
template <typename T, typename... Params>
[[nodiscard]] Result<std::optional<T>> QueryScalar(Connection& connection,
                                                   const StatementId id,
                                                   const Params&... params) {
  auto rows = connection.statement(id).Query(params...);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  T value{};
  auto found = rows->Next(value);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  if (!*found) {
    return std::nullopt;
  }
  return value;
}

}  // namespace lonems::db

#endif  // LONEMS_DB_CONNECTION_H_
