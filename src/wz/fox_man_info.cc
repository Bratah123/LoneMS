#include "wz/fox_man_info.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

// FoxManInfo::GetFoxManType 0x8B8C00 table off_1DFF2E0, by FoxManType
constexpr std::array<std::string_view, kFoxManTypeCount> kFoxManTypeNames = {
    "default", "rolePlaying"};

// CFoxManInfo::GetEvent 0x8B8C90, by FoxManEvent number - 1
constexpr std::array<std::string_view, kFoxManEventCount> kFoxManEventNames = {
    "heal", "fireBarrier", "foxBless", "bind", "levelup", "dead"};

}  // namespace

FoxManInfo FoxManInfo::Load(const WzPackage& etc_wz) {
  FoxManInfo info;
  const WzProperty image = etc_wz.root()["KannaFox.img"];
  for (size_t type = 0; type < kFoxManTypeCount; ++type) {
    const WzProperty events = image[kFoxManTypeNames[type]]["Event"];
    for (size_t event = 0; event < kFoxManEventCount; ++event) {
      const WzProperty node = events[kFoxManEventNames[event]];
      if (!node) {
        continue;
      }
      info.sets_[type][event] =
          FoxManActionSet{.skill_id = node.GetInt("skill", 0),
                          .remain_hp = node["condition"].GetInt(
                              "remainHp", kNoFoxManHpCondition)};
    }
  }
  return info;
}

const FoxManInfo& FoxManInfo::Get() { return GameData::Get().fox_man_info(); }

const FoxManActionSet* FoxManInfo::Find(const FoxManType type,
                                        const uint32_t event) const {
  const auto type_index = static_cast<size_t>(std::to_underlying(type));
  if (type_index >= kFoxManTypeCount || event == 0 ||
      event > kFoxManEventCount) {
    return nullptr;
  }
  const std::optional<FoxManActionSet>& set = sets_[type_index][event - 1];
  return set ? &*set : nullptr;
}

size_t FoxManInfo::action_set_count() const {
  size_t count = 0;
  for (const auto& sets : sets_) {
    for (const std::optional<FoxManActionSet>& set : sets) {
      count += set ? 1 : 0;
    }
  }
  return count;
}

}  // namespace lonems::wz
