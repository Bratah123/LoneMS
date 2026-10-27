#ifndef LONEMS_GAME_INVENTORY_ITEM_SN_ALLOCATOR_H_
#define LONEMS_GAME_INVENTORY_ITEM_SN_ALLOCATOR_H_

#include <array>
#include <asio/any_io_executor.hpp>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace lonems::db {
class Database;
}  // namespace lonems::db

namespace lonems::game::inventory {

// Item SNs for one game context, the next block prefetched in the background
class ItemSnAllocator : public std::enable_shared_from_this<ItemSnAllocator> {
 public:
  // Without a database the allocator only holds blocks given to AddBlock
  ItemSnAllocator(db::Database* database, asio::any_io_executor executor);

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

  db::Database* database_;
  asio::any_io_executor executor_;
  std::array<Block, 2> blocks_{};
  bool fetching_ = false;
};

}  // namespace lonems::game::inventory

#endif  // LONEMS_GAME_INVENTORY_ITEM_SN_ALLOCATOR_H_
