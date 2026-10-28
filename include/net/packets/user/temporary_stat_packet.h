#ifndef LONEMS_NET_PACKETS_USER_TEMPORARY_STAT_PACKET_H_
#define LONEMS_NET_PACKETS_USER_TEMPORARY_STAT_PACKET_H_

#include <cstdint>

#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packet.h"

namespace lonems::net::packets::user_remote {

// CUserRemote::OnSetTemporaryStat sub_1568E20, after CUserPool's id
[[nodiscard]] OutPacket UserTemporaryStatSet(
    uint32_t character_id, const game::stat::SecondaryStat& secondary_stat,
    const game::stat::TemporaryStats& temporary);

// CUserRemote::OnResetTemporaryStat sub_1568320, after CUserPool's id
[[nodiscard]] OutPacket UserTemporaryStatReset(
    uint32_t character_id, const game::stat::CharacterTemporaryStatFlag& flag);

}  // namespace lonems::net::packets::user_remote

#endif  // LONEMS_NET_PACKETS_USER_TEMPORARY_STAT_PACKET_H_
