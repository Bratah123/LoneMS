#ifndef LONEMS_SERVER_PASSWORD_HASHER_H_
#define LONEMS_SERVER_PASSWORD_HASHER_H_

#include <asio/any_io_executor.hpp>
#include <asio/post.hpp>
#include <concepts>
#include <cstddef>
#include <exception>
#include <optional>
#include <type_traits>
#include <utility>

#include "net/io_context_pool.h"
#include "util/log.h"

namespace lonems::server {

template <typename Work>
concept PasswordHashWork =
    std::invocable<Work&> && !std::is_void_v<std::invoke_result_t<Work&>>;

// Runs Argon2id work on its own threads, so a login burst never queues
// database work behind it
class PasswordHasher {
 public:
  explicit PasswordHasher(size_t thread_count);
  ~PasswordHasher() = default;

  PasswordHasher(const PasswordHasher&) = delete;
  PasswordHasher& operator=(const PasswordHasher&) = delete;
  PasswordHasher(PasswordHasher&&) = delete;
  PasswordHasher& operator=(PasswordHasher&&) = delete;

  void Start() { pool_.Start(); }
  void Stop() { pool_.Stop(); }
  void Join() { pool_.Join(); }

  [[nodiscard]] size_t thread_count() const { return pool_.size(); }

  // A throw is logged and done gets std::nullopt, so done always runs
  template <PasswordHashWork Work, typename Done>
  void Run(asio::any_io_executor reply_to, Work work, Done done) {
    asio::post(pool_.Next(), [reply_to = std::move(reply_to),
                              work = std::move(work),
                              done = std::move(done)] mutable {
      auto result = Invoke(work);
      asio::post(reply_to,
                 [done = std::move(done), result = std::move(result)] mutable {
                   done(std::move(result));
                 });
    });
  }

 private:
  template <PasswordHashWork Work>
  static std::optional<std::invoke_result_t<Work&>> Invoke(Work& work) {
    try {
      return work();
    } catch (const std::exception& error) {
      util::LogError("[PasswordHash] Work threw: {}", error.what());
    } catch (...) {
      util::LogError("[PasswordHash] Work threw an unknown exception.");
    }
    return std::nullopt;
  }

  net::IoContextPool pool_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_PASSWORD_HASHER_H_
