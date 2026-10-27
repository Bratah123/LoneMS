#include "server/shop_library.h"

#include <asio/post.hpp>
#include <exception>
#include <filesystem>
#include <memory>
#include <mutex>
#include <utility>

#include "game/shop/shop.h"
#include "util/log.h"

namespace lonems::server {

ShopLibrary::ShopLibrary(std::filesystem::path root)
    : root_(std::move(root)),
      current_(std::make_shared<const game::shop::ShopInfo>()),
      worker_guard_(asio::make_work_guard(worker_context_)),
      worker_([this] {
        while (true) {
          try {
            worker_context_.run();
            return;
          } catch (const std::exception& exception) {
            util::LogError("[Shop] reload thread: {}", exception.what());
          }
        }
      }) {}

ShopLibrary::~ShopLibrary() {
  worker_guard_.reset();
  worker_context_.stop();
  if (worker_.joinable()) {
    worker_.join();
  }
}

game::shop::ShopLoadResult ShopLibrary::Load() {
  game::shop::ShopLoadResult result = game::shop::LoadShopInfo(root_);
  if (result.errors.empty()) {
    const std::scoped_lock lock(mutex_);
    current_ = result.info;
  }
  return result;
}

std::shared_ptr<const game::shop::ShopInfo> ShopLibrary::current() const {
  const std::scoped_lock lock(mutex_);
  return current_;
}

void ShopLibrary::Subscribe(asio::io_context& context, Publish publish) {
  subscribers_.push_back({.context = &context, .publish = std::move(publish)});
}

void ShopLibrary::Reload(asio::io_context& reply_context, ReloadDone done) {
  asio::post(
      worker_context_, [this, &reply_context, done = std::move(done)] mutable {
        auto result = std::make_shared<game::shop::ShopLoadResult>(
            game::shop::LoadShopInfo(root_));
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
