#ifndef LONEMS_GAME_MINI_ROOM_SHOP_SHOP_DIRECTORY_H_
#define LONEMS_GAME_MINI_ROOM_SHOP_SHOP_DIRECTORY_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "game/item/item_slot.h"
#include "game/mini_room/shop/shop_scanner.h"

namespace lonems::game::mini_room {

struct ShopListing {
  int32_t item_id = 0;
  uint16_t bundles = 0;
  uint16_t per_bundle = 0;
  int64_t price = 0;
  int64_t expires = 0;
  std::unique_ptr<item::ItemSlot> equip;
};

struct PublishedShop {
  ShopLink link;
  std::string owner;
  std::string title;
  std::vector<ShopListing> listings;
};

struct ShopListingRef {
  std::shared_ptr<const PublishedShop> shop;
  size_t slot = 0;

  [[nodiscard]] const ShopListing& listing() const {
    return shop->listings[slot];
  }
  [[nodiscard]] ShopLink link() const {
    auto result = shop->link;
    result.item_id = listing().item_id;
    return result;
  }
};

// CUIShopScannerSearchResult 0x11FFF70 offers 200 in either price order
inline constexpr size_t kShopScanLimit = 200;
using ShopScanBuffer = std::array<ShopListingRef, kShopScanLimit>;

class ShopDirectory {
 public:
  void Publish(PublishedShop shop);
  void Remove(uint8_t channel, int32_t field_id, uint32_t sn);
  [[nodiscard]] std::span<const ShopListingRef> Find(
      int32_t item_id, bool descending, int64_t now,
      ShopScanBuffer& rows) const;
  [[nodiscard]] bool Contains(const ShopLink& link, int64_t now) const;
  void RecordSearch(int32_t item_id);
  [[nodiscard]] std::vector<int32_t> HotList() const;

 private:
  using ShopKey = std::tuple<uint8_t, int32_t, uint32_t>;
  using PriceIndex = std::multimap<std::pair<int32_t, int64_t>, ShopListingRef>;
  mutable std::mutex mutex_;
  PriceIndex prices_;
  std::map<ShopKey, std::vector<PriceIndex::iterator>> shops_;
  std::vector<int32_t> hot_list_;
  uint64_t generation_ = 0;
};

}  // namespace lonems::game::mini_room

#endif  // LONEMS_GAME_MINI_ROOM_SHOP_SHOP_DIRECTORY_H_
