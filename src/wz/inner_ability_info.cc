#include "wz/inner_ability_info.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

// GetRequireHonor 0x922CB0 adds this to every reset and returns it alone
constexpr int32_t kBaseResetHonorExp = 100;
// Rate has one entry per grade and Ability one per locked line
constexpr int32_t kMaxRequirePointIndex = 15;

std::vector<int32_t> LoadIndexed(const WzProperty node) {
  std::vector<int32_t> values;
  for (const WzProperty entry : node) {
    const std::optional<int32_t> index = util::ParseInt32(entry.name());
    if (!index || *index < 0 || *index > kMaxRequirePointIndex) {
      continue;
    }
    const auto at = static_cast<size_t>(*index);
    if (values.size() <= at) {
      values.resize(at + 1, 0);
    }
    values[at] = entry.GetInt(0);
  }
  values.shrink_to_fit();
  return values;
}

}  // namespace

InnerAbilityInfo InnerAbilityInfo::Load(const WzPackage& etc_wz) {
  const WzProperty points =
      etc_wz.root()["InnerAbility.img"]["OptionRequirePoint"];
  InnerAbilityInfo info;
  info.rank_lock_points_ = LoadIndexed(points["Rate"]);
  info.line_lock_points_ = LoadIndexed(points["Ability"]);
  return info;
}

const InnerAbilityInfo& InnerAbilityInfo::Get() {
  return GameData::Get().inner_ability_info();
}

int32_t InnerAbilityInfo::GetResetHonorExp(const int32_t rank_lock,
                                           const int32_t line_locks) const {
  if (rank_lock < 0 ||
      static_cast<size_t>(rank_lock) >= rank_lock_points_.size()) {
    return kBaseResetHonorExp;
  }
  int32_t points = kBaseResetHonorExp;
  if (rank_lock != 0) {
    points += rank_lock_points_[static_cast<size_t>(rank_lock)];
  }
  const int32_t index = line_locks - 1;
  if (index >= 0 && static_cast<size_t>(index) < line_lock_points_.size()) {
    points += line_lock_points_[static_cast<size_t>(index)];
  }
  return points;
}

}  // namespace lonems::wz
