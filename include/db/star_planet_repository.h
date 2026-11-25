#ifndef LONEMS_DB_STAR_PLANET_REPOSITORY_H_
#define LONEMS_DB_STAR_PLANET_REPOSITORY_H_

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "db/connection.h"
#include "db/star_planet_rows.h"

namespace lonems::db {

[[nodiscard]] Result<StarPlanetBoardRows> LoadStarPlanetBoard(
    Connection& connection, uint8_t world_id);
[[nodiscard]] Status UpsertStarPlanetRound(Connection& connection,
                                           uint8_t world_id,
                                           const StarPlanetRoundRow& round);
[[nodiscard]] Status UpsertStarPlanetMember(Connection& connection,
                                            uint8_t world_id,
                                            const StarPlanetMemberRow& row);
[[nodiscard]] Status UpsertStarPlanetGameScore(
    Connection& connection, uint8_t world_id,
    const StarPlanetGameScoreRow& row);
// One transaction: settled points, scores cleared, stars and round set
[[nodiscard]] Status ApplyStarPlanetRoundChange(
    Connection& connection, uint8_t world_id, const StarPlanetRoundRow& round,
    std::span<const StarPlanetSettledMember> members,
    std::span<const StarPlanetShiningStarRow> shining_stars);

[[nodiscard]] Result<AccountStarPlanetRow> LoadAccountStarPlanet(
    Connection& connection, uint32_t account_id, uint8_t world_id);
[[nodiscard]] Status UpsertAccountStarPlanet(Connection& connection,
                                             uint32_t account_id,
                                             uint8_t world_id,
                                             const AccountStarPlanetRow& row);

[[nodiscard]] Result<std::vector<StarFriendRow>> LoadStarFriends(
    Connection& connection, uint32_t character_id);
[[nodiscard]] Result<std::optional<StarFriendTargetRow>> FindStarFriendTarget(
    Connection& connection, std::string_view name);
[[nodiscard]] Result<int32_t> CountStarFriends(Connection& connection,
                                               uint32_t character_id,
                                               uint8_t flag);
[[nodiscard]] Status UpsertStarFriend(Connection& connection,
                                      uint32_t character_id, uint32_t friend_id,
                                      uint8_t flag);
[[nodiscard]] Status DeleteStarFriend(Connection& connection,
                                      uint32_t character_id,
                                      uint32_t friend_id);
[[nodiscard]] Result<std::vector<StarFriendPointRow>> LoadStarFriendPoints(
    Connection& connection, uint32_t character_id, uint8_t flag);

}  // namespace lonems::db

#endif  // LONEMS_DB_STAR_PLANET_REPOSITORY_H_
