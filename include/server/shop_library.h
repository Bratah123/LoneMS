#ifndef LONEMS_SERVER_SHOP_LIBRARY_H_
#define LONEMS_SERVER_SHOP_LIBRARY_H_

#include <asio/executor_work_guard.hpp>
#include <asio/io_context.hpp>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "game/shop/shop.h"

namespace lonems::server {

// Owns the shop files: loads them, and reloads them off the game threads
class ShopLibrary {
 public:
  using Publish =
      std::function<void(std::shared_ptr<const game::shop::ShopInfo>)>;
  using ReloadDone =
      std::move_only_function<void(const game::shop::ShopLoadResult&)>;

  explicit ShopLibrary(std::filesystem::path root);
  ~ShopLibrary();
  ShopLibrary(const ShopLibrary&) = delete;
  ShopLibrary& operator=(const ShopLibrary&) = delete;
  ShopLibrary(ShopLibrary&&) = delete;
  ShopLibrary& operator=(ShopLibrary&&) = delete;

  [[nodiscard]] const std::filesystem::path& root() const { return root_; }

  // Startup, on the caller's thread. Keeps the snapshot only without errors
  [[nodiscard]] game::shop::ShopLoadResult Load();
  [[nodiscard]] std::shared_ptr<const game::shop::ShopInfo> current() const;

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
  std::shared_ptr<const game::shop::ShopInfo> current_;
  std::vector<Subscriber> subscribers_;
  asio::io_context worker_context_;
  asio::executor_work_guard<asio::io_context::executor_type> worker_guard_;
  std::thread worker_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_SHOP_LIBRARY_H_
