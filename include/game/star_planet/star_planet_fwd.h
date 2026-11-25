#ifndef LONEMS_GAME_STAR_PLANET_STAR_PLANET_FWD_H_
#define LONEMS_GAME_STAR_PLANET_STAR_PLANET_FWD_H_

#include <memory>

namespace lonems::game::star_planet {

struct StarPlanetBoard;
struct StarPlanetData;

using StarPlanetBoardPtr = std::shared_ptr<const StarPlanetBoard>;

}  // namespace lonems::game::star_planet

#endif  // LONEMS_GAME_STAR_PLANET_STAR_PLANET_FWD_H_
