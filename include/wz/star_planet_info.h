#ifndef LONEMS_WZ_STAR_PLANET_INFO_H_
#define LONEMS_WZ_STAR_PLANET_INFO_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace lonems::wz {

class WzPackage;

// UI/StarCityUI.img/GradeInfo holds grades 0 to 12
inline constexpr size_t kStarPlanetGradeInfoCount = 13;
// UI/UIMiniGame.img/custom/element/info is keyed by game id 1 to 9
inline constexpr size_t kStarPlanetOptionGameCount = 10;

// UI/StarCityUI.img GradeInfo and UI/UIMiniGame.img custom option names
class StarPlanetInfo {
 public:
  [[nodiscard]] static StarPlanetInfo Load(const WzPackage& ui_wz);
  [[nodiscard]] static const StarPlanetInfo& Get();

  // GradeInfo/<grade>/benefit: items and icons, empty for an unknown grade
  [[nodiscard]] std::span<const int32_t> Benefits(int32_t grade) const;
  // custom/element/info/<game>/0: the options a game offers, 0 for none
  [[nodiscard]] int32_t OptionCount(int32_t game_id) const;
  [[nodiscard]] size_t benefit_count() const;

 private:
  std::array<std::vector<int32_t>, kStarPlanetGradeInfoCount> benefits_;
  std::array<int32_t, kStarPlanetOptionGameCount> option_counts_{};
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_STAR_PLANET_INFO_H_
