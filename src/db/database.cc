#include "db/database.h"

#include <mysql.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <memory>
#include <stdexcept>
#include <thread>

#include "db/connection.h"
#include "db/statements.h"
#include "util/log.h"
#include "util/time.h"

namespace lonems::db {

namespace {

constexpr std::chrono::milliseconds kDrainPollInterval{50};
constexpr std::chrono::seconds kDrainReportInterval{1};

struct ClientLibrary {
  ClientLibrary() { mysql_library_init(0, nullptr, nullptr); }
  ~ClientLibrary() { mysql_library_end(); }

  ClientLibrary(const ClientLibrary&) = delete;
  ClientLibrary& operator=(const ClientLibrary&) = delete;
  ClientLibrary(ClientLibrary&&) = delete;
  ClientLibrary& operator=(ClientLibrary&&) = delete;
};

void InitClientLibrary() { static const ClientLibrary library; }

Result<uint32_t> SelectSchemaVersion(Connection& connection) {
  auto rows = connection.statement(StatementId::kSelectSchemaVersion).Query();
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  uint32_t version = 0;
  auto found = rows->Next(version);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  return *found ? version : 0;
}

}  // namespace

Database::Database(const DbConfig& config, const size_t connection_count)
    : pool_("Database", connection_count) {
  InitClientLibrary();
  connections_.reserve(pool_.size());
  for (size_t i = 0; i < pool_.size(); ++i) {
    connections_.push_back(std::make_unique<Connection>(config, true));
    if (auto status = connections_.back()->Connect(); !status) {
      throw std::runtime_error(std::format(
          "cannot connect to MariaDB {}@{}:{}/{}: {}{}", config.user,
          config.host, config.port, config.schema, status.error().message,
          std::getenv("LONEMS_DB_PASSWORD") == nullptr
              ? " (LONEMS_DB_PASSWORD is not set in this process's "
                "environment, so the default password was used)"
              : ""));
    }
  }
  const auto version = SelectSchemaVersion(*connections_.front());
  if (!version) {
    throw std::runtime_error(
        std::format("cannot read schema_version: {}", version.error().message));
  }
  if (*version != kSchemaVersion) {
    throw std::runtime_error(std::format(
        "database schema is version {}, this build needs {}; apply the "
        "migrations in sql/migrations",
        *version, kSchemaVersion));
  }
  util::LogInfo("[Database] Connected to {}:{}/{} with {} connections.",
                config.host, config.port, config.schema, connections_.size());
}

Database::~Database() { Shutdown(); }

void Database::Start() {
  started_ = true;
  pool_.Start();
}

void Database::Shutdown() {
  if (!started_) {
    pool_.Drain();
    return;
  }
  started_ = false;
  const auto started = std::chrono::steady_clock::now();
  util::LogInfo("[Database] Finishing {} queued requests.", queued());
  auto next_report = started + kDrainReportInterval;
  while (queued() > 0) {
    std::this_thread::sleep_for(kDrainPollInterval);
    if (const auto now = std::chrono::steady_clock::now(); now >= next_report) {
      util::LogInfo("[Database] {} queued requests left.", queued());
      next_report = now + kDrainReportInterval;
    }
  }
  pool_.Drain();
  util::LogInfo("[Database] Finished in {:.0f} ms.",
                util::MillisSince(started));
}

}  // namespace lonems::db
