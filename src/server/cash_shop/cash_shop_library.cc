#include "server/cash_shop/cash_shop_library.h"

#include <asio/post.hpp>
#include <exception>
#include <filesystem>
#include <format>
#include <memory>
#include <mutex>
#include <utility>

#include "game/cash_shop/cash_shop.h"
#include "game/cash_shop/cash_shop_loader.h"
#include "net/packet.h"
#include "net/packets/stage/stage_packet.h"
#include "util/log.h"

namespace lonems::server {

CashShopLibrary::CashShopLibrary(std::filesystem::path root)
    : root_(std::move(root)),
      current_(std::make_shared<const game::cash_shop::CashShopInfo>()),
      worker_guard_(asio::make_work_guard(worker_context_)),
      worker_([this] {
        while (true) {
          try {
            worker_context_.run();
            return;
          } catch (const std::exception& exception) {
            util::LogError("[CashShop] reload thread: {}", exception.what());
          }
        }
      }) {}

CashShopLibrary::~CashShopLibrary() {
  worker_guard_.reset();
  worker_context_.stop();
  if (worker_.joinable()) {
    worker_.join();
  }
}

game::cash_shop::CashShopLoadResult CashShopLibrary::LoadChecked() const {
  game::cash_shop::CashShopLoadResult result =
      game::cash_shop::LoadCashShopInfo(root_);
  if (!result.errors.empty() || result.info == nullptr) {
    return result;
  }
  result.set_cash_shop_bytes =
      net::packets::stage::SetCashShopSizeWithoutCharacterData(*result.info);
  if (result.set_cash_shop_bytes + kSetCashShopCharacterDataReserve >
      net::kMaxSendPacketSize) {
    result.errors.push_back(
        {.path = (root_ / game::cash_shop::kCommodityFileName).generic_string(),
         .line = 0,
         .key = "on_sale",
         .message = std::format(
             "LP 365 SetCashShop is {} bytes without CharacterData, more "
             "than the {} left after the {} kept for CharacterData. Put "
             "fewer commodities on sale",
             result.set_cash_shop_bytes,
             net::kMaxSendPacketSize - kSetCashShopCharacterDataReserve,
             kSetCashShopCharacterDataReserve)});
    result.info = nullptr;
  }
  return result;
}

game::cash_shop::CashShopLoadResult CashShopLibrary::Load() {
  game::cash_shop::CashShopLoadResult result = LoadChecked();
  if (result.errors.empty()) {
    const std::scoped_lock lock(mutex_);
    current_ = result.info;
  }
  return result;
}

std::shared_ptr<const game::cash_shop::CashShopInfo> CashShopLibrary::current()
    const {
  const std::scoped_lock lock(mutex_);
  return current_;
}

void CashShopLibrary::Subscribe(asio::io_context& context, Publish publish) {
  subscribers_.push_back({.context = &context, .publish = std::move(publish)});
}

void CashShopLibrary::Reload(asio::io_context& reply_context, ReloadDone done) {
  asio::post(worker_context_, [this, &reply_context,
                               done = std::move(done)] mutable {
    auto result =
        std::make_shared<game::cash_shop::CashShopLoadResult>(LoadChecked());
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
