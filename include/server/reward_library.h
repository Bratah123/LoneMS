#ifndef LONEMS_SERVER_REWARD_LIBRARY_H_
#define LONEMS_SERVER_REWARD_LIBRARY_H_

#include <asio/executor_work_guard.hpp>
#include <asio/io_context.hpp>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "game/reward/reward.h"

namespace lonems::server {

// Owns the reward files: loads them, and reloads them off the game threads
class RewardLibrary {
 public:
  using Publish =
      std::function<void(std::shared_ptr<const game::reward::RewardInfo>)>;
  using ReloadDone =
      std::move_only_function<void(const game::reward::RewardLoadResult&)>;

  explicit RewardLibrary(std::filesystem::path root);
  ~RewardLibrary();
  RewardLibrary(const RewardLibrary&) = delete;
  RewardLibrary& operator=(const RewardLibrary&) = delete;
  RewardLibrary(RewardLibrary&&) = delete;
  RewardLibrary& operator=(RewardLibrary&&) = delete;

  [[nodiscard]] const std::filesystem::path& root() const { return root_; }

  // Startup, on the caller's thread. Keeps the snapshot only without errors
  [[nodiscard]] game::reward::RewardLoadResult Load();
  [[nodiscard]] std::shared_ptr<const game::reward::RewardInfo> current() const;

  // Only before any Reload. Each publish is posted to its context
  void Subscribe(asio::io_context& context, Publish publish);

  // Reads the files on the library thread. A failed reload changes nothing
  void Reload(asio::io_context& reply_context, ReloadDone done);

 private:
  struct Subscriber {
    asio::io_context* context = nullptr;
    Publish publish;
  };

  std::filesystem::path root_;
  mutable std::mutex mutex_;
  std::shared_ptr<const game::reward::RewardInfo> current_;
  std::vector<Subscriber> subscribers_;
  asio::io_context worker_context_;
  asio::executor_work_guard<asio::io_context::executor_type> worker_guard_;
  std::thread worker_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_REWARD_LIBRARY_H_
