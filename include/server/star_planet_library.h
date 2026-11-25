#ifndef LONEMS_SERVER_STAR_PLANET_LIBRARY_H_
#define LONEMS_SERVER_STAR_PLANET_LIBRARY_H_

#include <filesystem>
#include <string_view>

#include "game/star_planet/star_planet_data.h"
#include "server/data_library.h"

namespace lonems::server {

struct StarPlanetLibraryTraits {
  using Info = game::star_planet::StarPlanetData;
  using LoadResult = game::star_planet::StarPlanetLoadResult;
  static constexpr std::string_view kThreadLabel = "[StarPlanet] reload thread";

  [[nodiscard]] static LoadResult Load(const std::filesystem::path& root);
};

extern template class DataLibrary<StarPlanetLibraryTraits>;
using StarPlanetLibrary = DataLibrary<StarPlanetLibraryTraits>;

}  // namespace lonems::server

#endif  // LONEMS_SERVER_STAR_PLANET_LIBRARY_H_
