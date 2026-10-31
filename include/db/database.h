#ifndef LONEMS_DB_DATABASE_H_
#define LONEMS_DB_DATABASE_H_

#include <asio/any_io_executor.hpp>
#include <asio/post.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>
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
  // Blocks until all queued and callback-pending work finishes without stopping
  void WaitUntilIdle() const;
  // Runs every queued request first and logs the progress
  void Shutdown();

  void set_retry_base_delay(std::chrono::milliseconds delay) noexcept {
    retry_base_delay_ms_.store(std::max<int64_t>(0, delay.count()),
                               std::memory_order_relaxed);
  }

  [[nodiscard]] size_t connection_count() const { return connections_.size(); }
  [[nodiscard]] size_t queued() const {
    return queued_.load(std::memory_order_acquire);
  }
  [[nodiscard]] size_t in_flight() const noexcept {
    return in_flight_.load(std::memory_order_acquire);
  }

  // Work with the same shard key runs in submission order on one connection
  template <DatabaseWork Work, typename Done>
  void Run(uint64_t shard_key, asio::any_io_executor reply_to, Work work,
           Done done) {
    const size_t index = shard_key % connections_.size();
    CountGuard in_flight_guard(&in_flight_);
    CountGuard queued_guard(&queued_);
    asio::post(pool_.At(index),
               [this, index, in_flight_guard = std::move(in_flight_guard),
                queued_guard = std::move(queued_guard),
                reply_to = std::move(reply_to), work = std::move(work),
                done = std::move(done)] mutable {
                 auto result = Execute(index, work);
                 queued_guard.Release();
                 asio::post(reply_to, [in_flight_guard =
                                           std::move(in_flight_guard),
                                       done = std::move(done),
                                       result = std::move(result)] mutable {
                   (void)in_flight_guard;
                   done(std::move(result));
                 });
               });
  }

  template <DatabaseWork Work>
  void Run(uint64_t shard_key, Work work) {
    const size_t index = shard_key % connections_.size();
    CountGuard in_flight_guard(&in_flight_);
    CountGuard queued_guard(&queued_);
    asio::post(pool_.At(index),
               [this, index, in_flight_guard = std::move(in_flight_guard),
                queued_guard = std::move(queued_guard),
                work = std::move(work)] mutable {
                 (void)in_flight_guard;
                 auto result = Execute(index, work);
                 queued_guard.Release();
                 if (!result) {
                   util::LogError("[Database] Background work failed: {} ({})",
                                  result.error().message, result.error().code);
                 }
               });
  }

 private:
  class CountGuard {
   public:
    explicit CountGuard(std::atomic<size_t>* count) noexcept : count_(count) {
      count_->fetch_add(1, std::memory_order_acq_rel);
    }
    CountGuard(CountGuard&& other) noexcept
        : count_(std::exchange(other.count_, nullptr)) {}
    CountGuard(const CountGuard&) = delete;
    CountGuard& operator=(const CountGuard&) = delete;
    CountGuard& operator=(CountGuard&&) = delete;
    ~CountGuard() { Release(); }

    void Release() noexcept {
      if (std::atomic<size_t>* count = std::exchange(count_, nullptr);
          count != nullptr) {
        count->fetch_sub(1, std::memory_order_acq_rel);
      }
    }

   private:
    std::atomic<size_t>* count_;
  };

  static constexpr int kMaxAttempts = 4;
  static constexpr std::chrono::milliseconds kDefaultRetryBaseDelay{50};

  void SleepBeforeRetry(int attempt) const;

  // Reconnects a lost connection and retries retryable failures, so every
  // piece of work must be safe to run more than once
  template <DatabaseWork Work>
  std::invoke_result_t<Work&, Connection&> Execute(size_t index, Work& work) {
    Connection& connection = *connections_[index];
    for (int attempt = 1;; ++attempt) {
      if (!connection.connected()) {
        if (auto status = connection.Connect(); !status) {
          if (attempt == kMaxAttempts) {
            return std::unexpected(std::move(status.error()));
          }
          util::LogWarn(
              "[Database] Reconnect failed (attempt {}/{}): {} ({})", attempt,
              kMaxAttempts, status.error().message, status.error().code);
          SleepBeforeRetry(attempt);
          continue;
        }
      }
      auto result = Invoke(connection, work);
      if (result || !result.error().IsRetryable() || attempt == kMaxAttempts) {
        return result;
      }
      if (result.error().IsConnectionLost()) {
        connection.Disconnect();
      }
      util::LogWarn("[Database] Retrying (attempt {}/{}) after: {} ({})",
                    attempt, kMaxAttempts, result.error().message,
                    result.error().code);
      SleepBeforeRetry(attempt);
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
  std::atomic<size_t> in_flight_ = 0;
  std::atomic<int64_t> retry_base_delay_ms_{kDefaultRetryBaseDelay.count()};
  bool started_ = false;
};

}  // namespace lonems::db

#endif  // LONEMS_DB_DATABASE_H_
