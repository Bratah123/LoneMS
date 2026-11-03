#ifndef LONEMS_GAME_FIELD_FREE_MARKET_FREE_MARKET_H_
#define LONEMS_GAME_FIELD_FREE_MARKET_FREE_MARKET_H_

#include <cstdint>
#include <string_view>

namespace lonems::game::field {

// Map.wz info/mapMark of the Free Market entrance and every room
inline constexpr std::string_view kFreeMarketMapMark = "FreeMarket";

// Map.wz portal 0, the start point a room change lands on
inline constexpr uint8_t kFreeMarketRoomPortal = 0;

// UI.wz UIWindow2.img/Channel_MarketRoom/roomChange, CUIFreeMarketShift's list
[[nodiscard]] bool IsFreeMarketRoom(int32_t field_id);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_FREE_MARKET_FREE_MARKET_H_
