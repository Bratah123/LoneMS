#ifndef LONEMS_NET_PACKETS_USER_POOL_PACKET_H_
#define LONEMS_NET_PACKETS_USER_POOL_PACKET_H_

#include <cstdint>
#include <span>

#include "game/guild/guild_mark.h"
#include "net/packet.h"
#include "user/user.h"

namespace lonems::net::packets::user_pool {

// CUserPool::OnUserEnterField 0x155F9A0 -> CUserRemote::Init 0x1571810.
[[nodiscard]] OutPacket UserEnterField(
    const user::User& user, const game::guild::GuildMark& guild_mark);

// CUserPool::OnUserLeaveField 0x155DDD0.
[[nodiscard]] OutPacket UserLeaveField(uint32_t character_id);

// CUserRemote::OnMove 0x1557FD0: the character id, then the move path.
[[nodiscard]] OutPacket UserMove(uint32_t character_id,
                                 std::span<const uint8_t> move_path);

}  // namespace lonems::net::packets::user_pool

#endif  // LONEMS_NET_PACKETS_USER_POOL_PACKET_H_
