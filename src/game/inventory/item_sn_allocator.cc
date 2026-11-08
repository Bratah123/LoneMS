#include "game/inventory/item_sn_allocator.h"

#include <asio/post.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "db/character_repository.h"
#include "db/connection.h"
#include "db/database.h"
#include "util/log.h"

namespace lonems::game::inventory {

namespace {

// fetch the next block when a quarter of one is left
constexpr int64_t kPrefetchThreshold = db::kItemSnBlockSize / 4;
// every SN block is fetched on the first connection
constexpr uint64_t kItemSnShardKey = 0;

}  // namespace

ItemSnAllocator::ItemSnAllocator(db::Database* database,
                                 asio::any_io_executor executor)
    : database_(database), executor_(std::move(executor)) {}

ItemSnAllocator::ItemSnAllocator(asio::any_io_executor executor,
                                 BlockFetcher fetcher)
    : executor_(std::move(executor)), fetcher_(std::move(fetcher)) {}

size_t ItemSnAllocator::available() const {
  size_t count = 0;
  for (const Block& block : blocks_) {
    count += block.end > block.next ? static_cast<size_t>(block.end - block.next)
                                    : 0;
  }
  return count;
}

int64_t ItemSnAllocator::Take() {
  if (blocks_[0].next >= blocks_[0].end) {
    blocks_[0] = blocks_[1];
    blocks_[1] = {};
  }
  if (blocks_[0].next >= blocks_[0].end) {
    throw std::logic_error("ItemSnAllocator::Take called with no available SNs");
  }
  const int64_t sn = blocks_[0].next++;
  Prefetch();
  return sn;
}

void ItemSnAllocator::AddBlock(const int64_t first, const int64_t count) {
  if (count <= 0 || first > std::numeric_limits<int64_t>::max() - count) {
    return;
  }
  Block& target = blocks_[0].next >= blocks_[0].end ? blocks_[0] : blocks_[1];
  target = {.next = first, .end = first + count};
}

void ItemSnAllocator::Prefetch() {
  if ((database_ == nullptr && !fetcher_) ||
      std::holds_alternative<Fetching>(fetch_) ||
      std::cmp_greater(available(), kPrefetchThreshold) ||
      (blocks_[0].next < blocks_[0].end && blocks_[1].next < blocks_[1].end)) {
    return;
  }
  if (const auto* retry = std::get_if<RetryAfter>(&fetch_);
      retry != nullptr &&
      std::chrono::steady_clock::now() < retry->not_before) {
    return;
  }
  fetch_ = Fetching{};
  if (database_ != nullptr) {
    database_->Run(
        kItemSnShardKey, executor_,
        [](db::Connection& connection) {
          return db::AllocateItemSnBlock(connection);
        },
        [weak = weak_from_this()](db::Result<int64_t> result) {
          const std::shared_ptr<ItemSnAllocator> self = weak.lock();
          if (self == nullptr) {
            return;
          }
          if (!result) {
            self->FailPrefetch(result.error().message);
            return;
          }
          self->CompletePrefetch(*result);
        });
    return;
  }
  asio::post(executor_, [weak = weak_from_this()] {
    const std::shared_ptr<ItemSnAllocator> self = weak.lock();
    if (self == nullptr) {
      return;
    }
    try {
      std::expected<int64_t, std::string> result = self->fetcher_();
      if (!result) {
        self->FailPrefetch(result.error());
        return;
      }
      self->CompletePrefetch(*result);
    } catch (const std::exception& error) {
      self->FailPrefetch(error.what());
    } catch (...) {
      self->FailPrefetch("unknown exception");
    }
  });
}

void ItemSnAllocator::CompletePrefetch(const int64_t first) {
  if (first <= 0 ||
      first > std::numeric_limits<int64_t>::max() - db::kItemSnBlockSize) {
    FailPrefetch("invalid block start");
    return;
  }
  fetch_ = std::monostate{};
  AddBlock(first, db::kItemSnBlockSize);
  Prefetch();
}

void ItemSnAllocator::FailPrefetch(const std::string_view message) {
  fetch_ = RetryAfter{.not_before = std::chrono::steady_clock::now() +
                                    kItemSnPrefetchRetryDelay};
  util::LogError("[ItemSn] Block allocation failed: {}", message);
}

}  // namespace lonems::game::inventory
