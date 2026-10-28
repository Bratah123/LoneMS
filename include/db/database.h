#ifndef LONEMS_DB_DATABASE_H_
#define LONEMS_DB_DATABASE_H_

#include <asio/any_io_executor.hpp>
#include <asio/post.hpp>
#include <atomic>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "db/connection.h"
#include "net/io_context_pool.h"
#include "util/log.h"

namespace lonems::db {

template <typename Work>
concept DatabaseWork =
    std::invocable<Work&, Connection&> &&
    requires {
      typename std::invoke_result_t<Work&, Connection&>::error_type;
    } &&
    std::same_as<typename std::invoke_result_t<Work&, Connection&>::error_type,
                 DbError>;

class Database {
 public:
  Database(const DbConfig& config, size_t connection_count);
  ~Database();

  Database(const Database&) = delete;
  Database& operator=(const Database&) = delete;
  Database(Database&&) = delete;
  Database& operator=(Database&&) = delete;

  void Start();
  // Runs every queued request first and logs the progress
  void Shutdown();

  [[nodiscard]] size_t connection_count() const { return connections_.size(); }
  [[nodiscard]] size_t queued() const {
    return queued_.load(std::memory_order_relaxed);
  }

  // Work with the same shard key runs in submission order on one connection
  template <DatabaseWork Work, typename Done>
  void Run(uint64_t shard_key, asio::any_io_executor reply_to, Work work,
           Done done) {
    const size_t index = shard_key % connections_.size();
    queued_.fetch_add(1, std::memory_order_relaxed);
    asio::post(pool_.At(index), [this, index, reply_to = std::move(reply_to),
                                 work = std::move(work),
                                 done = std::move(done)] mutable {
      auto result = Execute(index, work);
      queued_.fetch_sub(1, std::memory_order_relaxed);
      asio::post(reply_to,
                 [done = std::move(done), result = std::move(result)] mutable {
                   done(std::move(result));
                 });
    });
  }

  template <DatabaseWork Work>
  void Run(uint64_t shard_key, Work work) {
    const size_t index = shard_key % connections_.size();
    queued_.fetch_add(1, std::memory_order_relaxed);
    asio::post(pool_.At(index), [this, index, work = std::move(work)] mutable {
      auto result = Execute(index, work);
      queued_.fetch_sub(1, std::memory_order_relaxed);
      if (!result) {
        util::LogError("[Database] Background work failed: {} ({})",
                       result.error().message, result.error().code);
      }
    });
  }

 private:
  static constexpr int kMaxAttempts = 3;

  // Reconnects a lost connection and retries retryable failures, so every
  // piece of work must be safe to run more than once
  template <DatabaseWork Work>
  std::invoke_result_t<Work&, Connection&> Execute(size_t index, Work& work) {
    Connection& connection = *connections_[index];
    for (int attempt = 1;; ++attempt) {
      if (!connection.connected()) {
        if (auto status = connection.Connect(); !status) {
          return std::unexpected(std::move(status.error()));
        }
      }
      auto result = Invoke(connection, work);
      if (result || !result.error().IsRetryable() || attempt == kMaxAttempts) {
        return result;
      }
      if (result.error().IsConnectionLost()) {
        connection.Disconnect();
      }
      util::LogWarn("[Database] Retrying after: {} ({})",
                    result.error().message, result.error().code);
    }
  }

  // A throw can leave a transaction open, so the connection is reset
  template <DatabaseWork Work>
  static std::invoke_result_t<Work&, Connection&> Invoke(Connection& connection,
                                                         Work& work) {
    std::string message;
    try {
      return work(connection);
    } catch (const std::exception& error) {
      message = error.what();
    } catch (...) {
      message = "unknown exception";
    }
    connection.Disconnect();
    util::LogError("[Database] Work threw: {}", message);
    return std::unexpected(
        DbError{.code = kErrorException, .message = std::move(message)});
  }

  net::IoContextPool pool_;
  std::vector<std::unique_ptr<Connection>> connections_;
  std::atomic<size_t> queued_ = 0;
  bool started_ = false;
};

}  // namespace lonems::db

#endif  // LONEMS_DB_DATABASE_H_
