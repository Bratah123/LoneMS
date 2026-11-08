#include "wz/time_gate_info.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

uint16_t ReadQuestId(const WzProperty node) {
  const int32_t quest_id = node.GetInt("quest", 0);
  return quest_id > 0 && std::cmp_less_equal(
                             quest_id, std::numeric_limits<uint16_t>::max())
             ? static_cast<uint16_t>(quest_id)
             : 0;
}

}  // namespace

TimeGateInfo TimeGateInfo::Load(const WzPackage& etc_wz) {
  TimeGateInfo info;
  for (const WzProperty village : etc_wz.root()["TimeGate.img"]) {
    const WzProperty dowsing = village["dowsing"];
    info.villages_.push_back(
        {.key = std::string(village.name()),
         .script = std::string(village["script"].GetString()),
         .quest_id = ReadQuestId(village),
         .quest_state = village.GetInt("state", 0),
         .enable = std::string(village["enable"].GetString()),
         .disable = std::string(village["disable"].GetString()),
         .dowsing = {
             .quest_id = ReadQuestId(dowsing),
             .value = std::string(dowsing["value"].GetString()),
             .state = dowsing.GetInt("state", kTimeGateDowsingAnyState)}});
  }
  std::ranges::sort(info.villages_, {}, &TimeGateVillage::key);
  return info;
}

const TimeGateInfo& TimeGateInfo::Get() {
  return GameData::Get().time_gate_info();
}

const TimeGateVillage* TimeGateInfo::GetInfo(const std::string_view key) const {
  const auto found =
      std::ranges::lower_bound(villages_, key, {}, &TimeGateVillage::key);
  return found != villages_.end() && found->key == key ? &*found : nullptr;
}

}  // namespace lonems::wz
