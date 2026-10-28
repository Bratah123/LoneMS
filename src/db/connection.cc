#include "db/connection.h"

#include <errmsg.h>
#include <mysql.h>
#include <mysqld_error.h>

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "db/statements.h"

namespace lonems::db {

namespace {

constexpr unsigned int kConnectTimeoutSeconds = 5;
constexpr unsigned int kReadWriteTimeoutSeconds = 30;

// MariaDB 10.2+ servers accept array binding (COM_STMT_BULK_EXECUTE)
constexpr uint64_t kMinBulkServerVersion = 100200;

bool BulkSupported(MYSQL* mysql) {
  const uint64_t version = mysql_get_server_version(mysql);
  const std::string_view info = mysql_get_server_info(mysql);
  return version >= kMinBulkServerVersion && info.contains("MariaDB");
}

std::string EnvironmentOr(const char* name, std::string fallback) {
  const char* value = std::getenv(name);
  return value != nullptr ? std::string(value) : std::move(fallback);
}

}  // namespace

DbConfig DbConfig::FromEnvironment() {
  DbConfig config;
  config.host = EnvironmentOr("LONEMS_DB_HOST", config.host);
  config.user = EnvironmentOr("LONEMS_DB_USER", config.user);
  config.password = EnvironmentOr("LONEMS_DB_PASSWORD", config.password);
  config.schema = EnvironmentOr("LONEMS_DB_NAME", config.schema);
  const std::string port = EnvironmentOr("LONEMS_DB_PORT", "");
  if (!port.empty()) {
    std::from_chars(port.data(), port.data() + port.size(), config.port);
  }
  return config;
}

bool DbError::IsConnectionLost() const {
  return code == CR_SERVER_GONE_ERROR || code == CR_SERVER_LOST ||
         code == CR_SERVER_LOST_EXTENDED || code == ER_CONNECTION_KILLED ||
         code == kErrorNotConnected;
}

bool DbError::IsRetryable() const {
  return IsConnectionLost() || code == ER_LOCK_DEADLOCK ||
         code == ER_LOCK_WAIT_TIMEOUT;
}

bool DbError::IsDuplicateKey() const { return code == ER_DUP_ENTRY; }

bool DbError::IsNoReferencedRow() const {
  return code == ER_NO_REFERENCED_ROW_2;
}

namespace internal {

DbError StatementError(MYSQL_STMT* statement) {
  return {.code = mysql_stmt_errno(statement),
          .message = mysql_stmt_error(statement)};
}

DbError BindMismatch(const size_t expected, const size_t actual) {
  return {.code = kErrorBindMismatch,
          .message = std::format("statement takes {} values, {} were bound",
                                 expected, actual)};
}

}  // namespace internal

Status Statement::Prepare(MYSQL* mysql, const std::string_view sql) {
  statement_.reset(mysql_stmt_init(mysql));
  if (statement_ == nullptr) {
    return std::unexpected(
        DbError{.code = mysql_errno(mysql), .message = mysql_error(mysql)});
  }
  if (mysql_stmt_prepare(statement_.get(), sql.data(), sql.size()) != 0) {
    DbError error = internal::StatementError(statement_.get());
    error.message = std::format("{} (in: {})", error.message, sql);
    statement_.reset();
    return std::unexpected(std::move(error));
  }
  param_count_ = mysql_stmt_param_count(statement_.get());
  bulk_supported_ = BulkSupported(mysql);
  return {};
}

Status Statement::SetArrayBinding(const size_t row_size, const size_t count) {
  const auto array_size = static_cast<unsigned int>(count);
  const size_t bytes_per_row = row_size;
  if (mysql_stmt_attr_set(statement_.get(), STMT_ATTR_ARRAY_SIZE,
                          &array_size) != 0 ||
      mysql_stmt_attr_set(statement_.get(), STMT_ATTR_ROW_SIZE,
                          &bytes_per_row) != 0) {
    return std::unexpected(internal::StatementError(statement_.get()));
  }
  return {};
}

Connection::Connection(DbConfig config, const bool prepare_statements)
    : config_(std::move(config)), prepare_statements_(prepare_statements) {}

Status Connection::Connect() {
  Disconnect();
  std::unique_ptr<MYSQL, internal::MysqlCloser> mysql(mysql_init(nullptr));
  if (mysql == nullptr) {
    return std::unexpected(
        DbError{.code = CR_OUT_OF_MEMORY, .message = "mysql_init failed"});
  }
  const my_bool reconnect = 0;
  mysql_options(mysql.get(), MYSQL_OPT_RECONNECT, &reconnect);
  mysql_options(mysql.get(), MYSQL_OPT_CONNECT_TIMEOUT,
                &kConnectTimeoutSeconds);
  mysql_options(mysql.get(), MYSQL_OPT_READ_TIMEOUT, &kReadWriteTimeoutSeconds);
  mysql_options(mysql.get(), MYSQL_OPT_WRITE_TIMEOUT,
                &kReadWriteTimeoutSeconds);
  mysql_options(mysql.get(), MYSQL_SET_CHARSET_NAME, "utf8mb4");
  mysql_options(mysql.get(), MYSQL_INIT_COMMAND,
                "SET SESSION TRANSACTION ISOLATION LEVEL READ COMMITTED");
  mysql_options(mysql.get(), MYSQL_INIT_COMMAND,
                "SET SESSION time_zone = '+00:00', sql_mode = "
                "'STRICT_ALL_TABLES,NO_ZERO_DATE,ERROR_FOR_DIVISION_BY_ZERO,"
                "NO_ENGINE_SUBSTITUTION'");
  if (mysql_real_connect(
          mysql.get(), config_.host.c_str(), config_.user.c_str(),
          config_.password.c_str(),
          config_.schema.empty() ? nullptr : config_.schema.c_str(),
          config_.port, nullptr, 0) == nullptr) {
    return std::unexpected(DbError{.code = mysql_errno(mysql.get()),
                                   .message = mysql_error(mysql.get())});
  }
  mysql_ = std::move(mysql);
  if (!prepare_statements_) {
    return {};
  }
  for (size_t i = 0; i < kStatementCount; ++i) {
    const auto id = static_cast<StatementId>(i);
    if (auto status = statements_[i].Prepare(mysql_.get(), StatementSql(id));
        !status) {
      Disconnect();
      return status;
    }
  }
  return {};
}

void Connection::Disconnect() {
  statements_ = {};
  mysql_.reset();
}

uint64_t Connection::thread_id() const {
  return mysql_ != nullptr ? mysql_thread_id(mysql_.get()) : 0;
}

DbError Connection::Error() const {
  return {.code = mysql_errno(mysql_.get()),
          .message = mysql_error(mysql_.get())};
}

Result<Statement> Connection::Prepare(const std::string_view sql) {
  if (mysql_ == nullptr) {
    return std::unexpected(
        DbError{.code = kErrorNotConnected, .message = "not connected"});
  }
  Statement statement;
  if (auto status = statement.Prepare(mysql_.get(), sql); !status) {
    return std::unexpected(std::move(status.error()));
  }
  return statement;
}

Status Connection::ExecuteText(const std::string_view sql) {
  if (mysql_ == nullptr) {
    return std::unexpected(
        DbError{.code = kErrorNotConnected, .message = "not connected"});
  }
  if (mysql_real_query(mysql_.get(), sql.data(), sql.size()) != 0) {
    return std::unexpected(Error());
  }
  return DrainResults();
}

Status Connection::ExecuteScript(const std::string_view sql) {
  if (mysql_ == nullptr) {
    return std::unexpected(
        DbError{.code = kErrorNotConnected, .message = "not connected"});
  }
  if (mysql_set_server_option(mysql_.get(), MYSQL_OPTION_MULTI_STATEMENTS_ON) !=
      0) {
    return std::unexpected(Error());
  }
  Status status = mysql_real_query(mysql_.get(), sql.data(), sql.size()) == 0
                      ? DrainResults()
                      : std::unexpected(Error());
  if (mysql_set_server_option(mysql_.get(),
                              MYSQL_OPTION_MULTI_STATEMENTS_OFF) != 0 &&
      status) {
    status = std::unexpected(Error());
  }
  return status;
}

Status Connection::DrainResults() {
  while (true) {
    MYSQL_RES* result = mysql_store_result(mysql_.get());
    if (result != nullptr) {
      mysql_free_result(result);
    } else if (mysql_field_count(mysql_.get()) != 0) {
      return std::unexpected(Error());
    }
    const int next = mysql_next_result(mysql_.get());
    if (next < 0) {
      return {};
    }
    if (next > 0) {
      return std::unexpected(Error());
    }
  }
}

}  // namespace lonems::db
