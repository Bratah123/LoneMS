#include "server/reward_library.h"

#include <asio/post.hpp>
#include <exception>
#include <filesystem>
#include <memory>
#include <mutex>
#include <utility>

#include "game/reward/reward.h"
#include "util/log.h"

namespace lonems::server {

RewardLibrary::RewardLibrary(std::filesystem::path root)
    : root_(std::move(root)),
      current_(std::make_shared<const game::reward::RewardInfo>()),
      worker_guard_(asio::make_work_guard(worker_context_)),
      worker_([this] {
        while (true) {
          try {
            worker_context_.run();
            return;
          } catch (const std::exception& exception) {
            util::LogError("[Reward] reload thread: {}", exception.what());
          }
        }
      }) {}

RewardLibrary::~RewardLibrary() {
  worker_guard_.reset();
  worker_context_.stop();
  if (worker_.joinable()) {
    worker_.join();
  }
}

game::reward::RewardLoadResult RewardLibrary::Load() {
  game::reward::RewardLoadResult result = game::reward::LoadRewardInfo(root_);
  if (result.errors.empty()) {
    const std::scoped_lock lock(mutex_);
    current_ = result.info;
  }
  return result;
}

std::shared_ptr<const game::reward::RewardInfo> RewardLibrary::current() const {
  const std::scoped_lock lock(mutex_);
  return current_;
}

void RewardLibrary::Subscribe(asio::io_context& context, Publish publish) {
  subscribers_.push_back({.context = &context, .publish = std::move(publish)});
}

void RewardLibrary::Reload(asio::io_context& reply_context, ReloadDone done) {
  asio::post(
      worker_context_, [this, &reply_context, done = std::move(done)] mutable {
        auto result = std::make_shared<game::reward::RewardLoadResult>(
            game::reward::LoadRewardInfo(root_));
        if (result->errors.empty()) {
          {
            const std::scoped_lock lock(mutex_);
            current_ = result->info;
          }
          for (const Subscriber& subscriber : subscribers_) {
            asio::post(*subscriber.context,
                       [publish = subscriber.publish, info = result->info] {
                         publish(info);
                       });
          }
        }
        asio::post(reply_context,
                   [result, done = std::move(done)] mutable { done(*result); });
      });
}

}  // namespace lonems::server
