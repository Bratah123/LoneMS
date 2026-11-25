#include "server/star_planet_library.h"

#include <filesystem>

#include "game/star_planet/star_planet_data.h"
#include "server/data_library.h"

namespace lonems::server {

StarPlanetLibraryTraits::LoadResult StarPlanetLibraryTraits::Load(
    const std::filesystem::path& root) {
  return game::star_planet::LoadStarPlanetInfo(root);
}

template class DataLibrary<StarPlanetLibraryTraits>;

}  // namespace lonems::server
