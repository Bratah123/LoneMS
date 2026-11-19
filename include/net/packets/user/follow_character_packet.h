#ifndef LONEMS_NET_PACKETS_USER_FOLLOW_CHARACTER_PACKET_H_
#define LONEMS_NET_PACKETS_USER_FOLLOW_CHARACTER_PACKET_H_

#include <cstdint>

#include "game/field/follow_character.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {
[[nodiscard]] OutPacket SetPassenserRequest(uint32_t passenger_id);
}  // namespace lonems::net::packets::wvs_context

namespace lonems::net::packets::user {
[[nodiscard]] OutPacket UserPassiveMove(std::span<const uint8_t> move_path);
[[nodiscard]] OutPacket UserFollowCharacter(uint32_t passenger_id,
                                            uint32_t driver_id);
[[nodiscard]] OutPacket UserFollowCharacterTransfer(uint32_t passenger_id,
                                                    int32_t x, int32_t y);
[[nodiscard]] OutPacket UserFollowCharacterFailed(
    game::field::FollowCharacterFailure failure, uint32_t target_id);
}  // namespace lonems::net::packets::user

#endif  // LONEMS_NET_PACKETS_USER_FOLLOW_CHARACTER_PACKET_H_
