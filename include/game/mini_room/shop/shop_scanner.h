#ifndef LONEMS_GAME_MINI_ROOM_SHOP_SHOP_SCANNER_H_
#define LONEMS_GAME_MINI_ROOM_SHOP_SHOP_SCANNER_H_

#include <cstdint>
#include <vector>

namespace lonems::game::mini_room {

// RunShopScanner 0x16A4CA0 admits the Free Market entrance through room 22
[[nodiscard]] constexpr bool IsShopScannerField(const int32_t field_id) {
  return field_id >= 910000000 && field_id <= 910000022;
}

struct ShopLink {
  uint32_t sn = 0;
  int32_t field_id = 0;
  uint32_t owner_id = 0;
  uint8_t channel_id = 0;
  uint64_t generation = 0;
  int32_t item_id = 0;
};

struct ShopScanResults {
  std::vector<ShopLink> shops;
};

}  // namespace lonems::game::mini_room

#endif  // LONEMS_GAME_MINI_ROOM_SHOP_SHOP_SCANNER_H_
