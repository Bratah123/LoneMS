#ifndef LONEMS_GAME_INVENTORY_ITEM_SN_ALLOCATOR_H_
#define LONEMS_GAME_INVENTORY_ITEM_SN_ALLOCATOR_H_

#include <array>
#include <asio/any_io_executor.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <variant>

namespace lonems::db {
class Database;
}  // namespace lonems::db

namespace lonems::game::inventory {

// Cooldown after a failed block allocation before asking the database again
inline constexpr auto kItemSnPrefetchRetryDelay = std::chrono::seconds(1);

// Item SNs for one game context, the next block prefetched in the background
class ItemSnAllocator : public std::enable_shared_from_this<ItemSnAllocator> {
 public:
  using BlockFetcher = std::function<std::expected<int64_t, std::string>()>;

  // Without a database the allocator only holds blocks given to AddBlock
  ItemSnAllocator(db::Database* database, asio::any_io_executor executor);
  ItemSnAllocator(asio::any_io_executor executor, BlockFetcher fetcher);

  [[nodiscard]] size_t available() const;
  // Precondition: available() > 0
  [[nodiscard]] int64_t Take();
  void AddBlock(int64_t first, int64_t count);
  // Fetches a block when a quarter of one or less is left
  void Prefetch();

 private:
  struct Block {
    int64_t next = 0;
    int64_t end = 0;
  };
  struct Fetching {};
  struct RetryAfter {
    std::chrono::steady_clock::time_point not_before;
  };
  using FetchState = std::variant<std::monostate, Fetching, RetryAfter>;

  void CompletePrefetch(int64_t first);
  void FailPrefetch(std::string_view message);

  db::Database* database_ = nullptr;
  asio::any_io_executor executor_;
  BlockFetcher fetcher_;
  std::array<Block, 2> blocks_{};
  FetchState fetch_;
};

}  // namespace lonems::game::inventory

#endif  // LONEMS_GAME_INVENTORY_ITEM_SN_ALLOCATOR_H_
