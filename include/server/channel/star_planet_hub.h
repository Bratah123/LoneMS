#ifndef LONEMS_SERVER_CHANNEL_STAR_PLANET_HUB_H_
#define LONEMS_SERVER_CHANNEL_STAR_PLANET_HUB_H_

#include <cstdint>
#include <optional>
#include <span>

#include "user/user_fwd.h"
#include "world/channel.h"

namespace lonems::game::field {
class Field;
}  // namespace lonems::game::field

namespace lonems::server {

// A hub channel takes users while its Star Planet count is below 56
[[nodiscard]] bool HasStarPlanetRoom(const world::Channel& channel);

// 340000009 when the channel is no hub, or full outside a transfer
[[nodiscard]] std::optional<int32_t> StarPlanetEntryFallback(
    int32_t saved_field, const world::Channel& channel, bool transfer);

// The cash shop refusals the migrate fieldLimit bit leaves to Star Planet
[[nodiscard]] bool IsStarPlanetCashShopRefused(const game::field::Field& field,
                                               bool in_world_event);

// Answers a request a hub field forbids. The packet starts at its opcode
bool RefuseStarPlanetFieldRequest(user::User& user,
                                  std::span<const uint8_t> packet);

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_STAR_PLANET_HUB_H_
