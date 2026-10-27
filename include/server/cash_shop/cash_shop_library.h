#ifndef LONEMS_SERVER_CASH_SHOP_CASH_SHOP_LIBRARY_H_
#define LONEMS_SERVER_CASH_SHOP_CASH_SHOP_LIBRARY_H_

#include <asio/executor_work_guard.hpp>
#include <asio/io_context.hpp>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "game/cash_shop/cash_shop.h"
#include "game/cash_shop/cash_shop_loader.h"

namespace lonems::server {

// LP 365 room kept for the CharacterData, the largest character it allows
inline constexpr size_t kSetCashShopCharacterDataReserve = size_t{24} * 1024;

// Owns the catalog: loads it, and reloads it off the game threads
class CashShopLibrary {
 public:
  using Publish =
      std::function<void(std::shared_ptr<const game::cash_shop::CashShopInfo>)>;
  using ReloadDone =
      std::move_only_function<void(const game::cash_shop::CashShopLoadResult&)>;

  explicit CashShopLibrary(std::filesystem::path root);
  ~CashShopLibrary();
  CashShopLibrary(const CashShopLibrary&) = delete;
  CashShopLibrary& operator=(const CashShopLibrary&) = delete;
  CashShopLibrary(CashShopLibrary&&) = delete;
  CashShopLibrary& operator=(CashShopLibrary&&) = delete;

  [[nodiscard]] const std::filesystem::path& root() const { return root_; }

  // Startup, on the caller's thread. Keeps the snapshot only without errors
  [[nodiscard]] game::cash_shop::CashShopLoadResult Load();
  [[nodiscard]] std::shared_ptr<const game::cash_shop::CashShopInfo> current()
      const;

  // Only before any Reload. Each publish is posted to its context
  void Subscribe(asio::io_context& context, Publish publish);

  // Reads the file on the library thread. A failed reload changes nothing
  void Reload(asio::io_context& reply_context, ReloadDone done);

 private:
  struct Subscriber {
    asio::io_context* context = nullptr;
    Publish publish;
  };

  [[nodiscard]] game::cash_shop::CashShopLoadResult LoadChecked() const;

  std::filesystem::path root_;
  mutable std::mutex mutex_;
  std::shared_ptr<const game::cash_shop::CashShopInfo> current_;
  std::vector<Subscriber> subscribers_;
  asio::io_context worker_context_;
  asio::executor_work_guard<asio::io_context::executor_type> worker_guard_;
  std::thread worker_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CASH_SHOP_CASH_SHOP_LIBRARY_H_
