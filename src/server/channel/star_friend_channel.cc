#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field.h"
#include "game/star_planet/star_planet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "world/friends/friend_service.h"
#include "world/friends/star_friend.h"

namespace lonems::server {

world::friends::StarFriendPresence ChannelServer::MakeStarFriendPresence(
    const user::User& user) {
  const game::character::CharacterRecords& records =
      user.character_data().records();
  const game::character::StarPlanetRecord& record =
      game::star_planet::StarPlanetRecordOf(records);
  const game::field::Field* field = user.field();
  world::friends::StarFriendPresence presence{
      .in_star_planet = field != nullptr &&
                        game::constants::IsStarPlanetField(field->field_id()),
      .game_master = user.account().IsAdminAccount(),
      .point = {.star_point = record.star_point, .max_point = {}}};
  presence.point.max_point[game::constants::kStarPlanetRankIndexTotal] =
      record.star_point;
  for (const game::constants::StarPlanetMiniGame game :
       game::constants::kStarPlanetMiniGames) {
    if (const game::character::StarPlanetGameRecord* played =
            game::star_planet::FindStarPlanetGame(records, game)) {
      presence.point.max_point[std::to_underlying(game)] =
          static_cast<int32_t>(std::clamp<int64_t>(
              played->high_score, 0, std::numeric_limits<int32_t>::max()));
    }
  }
  return presence;
}

void ChannelServer::OnStarPlanetPresenceChanged(const user::User& user) {
  if (friend_service_ != nullptr) {
    friend_service_->OnStarPlanetChanged(user.character_id(),
                                         MakeStarFriendPresence(user));
  }
}

}  // namespace lonems::server
