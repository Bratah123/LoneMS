#include "game/inventory/item_sn_allocator.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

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

size_t ItemSnAllocator::available() const {
  size_t count = 0;
  for (const Block& block : blocks_) {
    count += static_cast<size_t>(block.end - block.next);
  }
  return count;
}

int64_t ItemSnAllocator::Take() {
  if (blocks_[0].next == blocks_[0].end) {
    blocks_[0] = blocks_[1];
    blocks_[1] = {};
  }
  const int64_t sn = blocks_[0].next++;
  Prefetch();
  return sn;
}

void ItemSnAllocator::AddBlock(const int64_t first, const int64_t count) {
  if (count <= 0) {
    return;
  }
  Block& target = blocks_[0].next == blocks_[0].end ? blocks_[0] : blocks_[1];
  target = {.next = first, .end = first + count};
}

void ItemSnAllocator::Prefetch() {
  if (database_ == nullptr || fetching_ ||
      std::cmp_greater(available(), kPrefetchThreshold) ||
      (blocks_[0].next != blocks_[0].end &&
       blocks_[1].next != blocks_[1].end)) {
    return;
  }
  fetching_ = true;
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
        self->fetching_ = false;
        if (!result) {
          util::LogError("[ItemSn] Block allocation failed: {}",
                         result.error().message);
          return;
        }
        self->AddBlock(*result, db::kItemSnBlockSize);
        self->Prefetch();
      });
}

}  // namespace lonems::game::inventory
