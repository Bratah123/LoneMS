#ifndef LONEMS_GAME_ITEM_PORTABLE_CHAIR_H_
#define LONEMS_GAME_ITEM_PORTABLE_CHAIR_H_

#include <cstdint>

namespace lonems::game::item {

// is_portable_chair_item 0x6DA830: item id / 10000 of an install chair
inline constexpr int32_t kPortableChairCategory = 301;
// get_cashslot_item_type 0x55A1D0 case 520: id / 1000 5204 is type 115
inline constexpr int32_t kCashPortableChairGroup = 5204;

// is_portable_chair_item 0x6DA830
[[nodiscard]] constexpr bool IsPortableChairItem(const int32_t item_id) {
  return item_id / 10000 == kPortableChairCategory ||
         item_id / 1000 == kCashPortableChairGroup;
}

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_PORTABLE_CHAIR_H_
