#ifndef LONEMS_GAME_CONSTANTS_ITEM_SHOP_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_ITEM_SHOP_CONSTANTS_H_

#include <cstdint>

namespace lonems::game::constants {

// A daily buy limit resets at 00:00 UTC
inline constexpr int64_t kShopDayMillis = 86'400'000;
// A weekly buy limit resets on Monday 00:00 UTC
inline constexpr int64_t kShopWeekMillis = 7 * kShopDayMillis;
// 1970-01-01 was a Thursday, so Monday is 4 days on
inline constexpr int64_t kShopWeekStartOffsetMillis = 4 * kShopDayMillis;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_ITEM_SHOP_CONSTANTS_H_
