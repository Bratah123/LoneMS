#include "game/field/free_market/free_market.h"

#include <algorithm>
#include <cstdint>
#include <vector>

#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::game::field {

namespace {

std::vector<int32_t> LoadFreeMarketRooms() {
  std::vector<int32_t> rooms;
  const wz::WzPackage* ui = wz::GameData::Get().package("UI.wz");
  if (ui != nullptr) {
    for (const wz::WzProperty room :
         ui->root()["UIWindow2.img"]["Channel_MarketRoom"]["roomChange"]) {
      if (const int32_t field_id = room.GetInt(); field_id > 0) {
        rooms.push_back(field_id);
      }
    }
  }
  std::ranges::sort(rooms);
  const auto [first, last] = std::ranges::unique(rooms);
  rooms.erase(first, last);
  rooms.shrink_to_fit();
  return rooms;
}

}  // namespace

bool IsFreeMarketRoom(const int32_t field_id) {
  static const std::vector<int32_t> rooms = LoadFreeMarketRooms();
  return std::ranges::binary_search(rooms, field_id);
}

}  // namespace lonems::game::field
