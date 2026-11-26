#include "wz/item_pot_life_info.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

#include "util/find.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

ItemPotLifeInfo ItemPotLifeInfo::Load(const WzPackage& etc_wz) {
  ItemPotLifeInfo info;
  for (const WzProperty entry : etc_wz.root()["ItemPotLifeInfo.img"]) {
    const std::optional<int32_t> life_id = util::ParseInt32(entry.name());
    const WzProperty life_info = entry["info"];
    const int32_t type = life_info.GetInt("type", 0);
    if (!life_id || *life_id <= 0 ||
        (type != std::to_underlying(ItemPotLifeType::kLife) &&
         type != std::to_underlying(ItemPotLifeType::kBuff))) {
      util::LogWarn("[WZ] ItemPotLifeInfo {} has type {}, skipped",
                    entry.name(), type);
      continue;
    }
    ItemPotLife life{.life_id = *life_id,
                     .type = static_cast<ItemPotLifeType>(type),
                     .consume_item_id = life_info.GetInt("counsumeItem", 0),
                     .max_level = 0,
                     .sub_info = {}};
    const uint32_t levels = entry["level"].child_count();
    if (levels > 0) {
      life.max_level = static_cast<uint8_t>(
          std::min<uint32_t>(levels - 1, std::numeric_limits<uint8_t>::max()));
    }
    if (const WzProperty sub = life_info["subInfo"]; sub.valid()) {
      life.sub_info = {.direction = sub.GetInt("direction", -1),
                       .add_sleep = sub.GetInt("addSleep", 0),
                       .wake_up = sub.GetInt("wakeUp", 0),
                       .emergency_food = sub.GetInt("emergencyFood", 0),
                       .add_friendly = sub.GetInt("addFriendly", 0)};
    }
    info.lives_.push_back(life);
  }
  std::ranges::stable_sort(info.lives_, {}, &ItemPotLife::life_id);
  const auto [duplicates, end] =
      std::ranges::unique(info.lives_, {}, &ItemPotLife::life_id);
  if (duplicates != end) {
    util::LogWarn("[WZ] ItemPotLifeInfo lists a life twice, the first is kept");
    info.lives_.erase(duplicates, end);
  }
  info.lives_.shrink_to_fit();
  return info;
}

const ItemPotLifeInfo& ItemPotLifeInfo::Get() {
  return GameData::Get().item_pot_life_info();
}

const ItemPotLife* ItemPotLifeInfo::Find(const int32_t life_id) const {
  return util::FindSorted(lives_, life_id, &ItemPotLife::life_id);
}

}  // namespace lonems::wz
