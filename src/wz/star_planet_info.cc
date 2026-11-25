#include "wz/star_planet_info.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

StarPlanetInfo StarPlanetInfo::Load(const WzPackage& ui_wz) {
  StarPlanetInfo info;
  const WzProperty grades = ui_wz.root()["StarCityUI.img"]["GradeInfo"];
  for (size_t grade = 0; grade < kStarPlanetGradeInfoCount; ++grade) {
    std::vector<int32_t>& benefits = info.benefits_[grade];
    // GradeInfo/12/benefit/5 is a double node, so read every number type
    for (const WzProperty benefit : grades[std::to_string(grade)]["benefit"]) {
      if (const auto id = static_cast<int32_t>(benefit.GetDouble()); id > 0) {
        benefits.push_back(id);
      }
    }
    benefits.shrink_to_fit();
  }
  const WzProperty games =
      ui_wz.root()["UIMiniGame.img"]["custom"]["element"]["info"];
  for (size_t game = 0; game < kStarPlanetOptionGameCount; ++game) {
    const WzProperty names = games[std::to_string(game)]["0"];
    int32_t count = 0;
    while (names[std::to_string(count)].valid()) {
      ++count;
    }
    info.option_counts_[game] = count;
  }
  return info;
}

const StarPlanetInfo& StarPlanetInfo::Get() {
  return GameData::Get().star_planet_info();
}

std::span<const int32_t> StarPlanetInfo::Benefits(const int32_t grade) const {
  if (grade < 0 || std::cmp_greater_equal(grade, benefits_.size())) {
    return {};
  }
  return benefits_[static_cast<size_t>(grade)];
}

int32_t StarPlanetInfo::OptionCount(const int32_t game_id) const {
  if (game_id < 0 || std::cmp_greater_equal(game_id, option_counts_.size())) {
    return 0;
  }
  return option_counts_[static_cast<size_t>(game_id)];
}

size_t StarPlanetInfo::benefit_count() const {
  size_t count = 0;
  for (const std::vector<int32_t>& benefits : benefits_) {
    count += benefits.size();
  }
  return count;
}

}  // namespace lonems::wz
