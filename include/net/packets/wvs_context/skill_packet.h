#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_SKILL_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_SKILL_PACKET_H_

#include <span>

#include "game/character/character_data.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnChangeSkillRecordResult 0x16FF570
[[nodiscard]] OutPacket ChangeSkillRecordResult(
    std::span<const game::character::SkillRecord> skills,
    bool excl_request_sent, bool show_chat_log);

// CWvsContext::OnTemporaryStatSet 0x16F0B50, the stats in flag
[[nodiscard]] OutPacket TemporaryStatSet(
    const game::stat::SecondaryStat& secondary_stat,
    const game::stat::TemporaryStats& stats,
    const game::stat::CharacterTemporaryStatFlag& flag,
    game::stat::TemporaryStatClock::time_point now);

// CWvsContext::OnTemporaryStatReset 0x16D3660, the stats left of flag
[[nodiscard]] OutPacket TemporaryStatReset(
    const game::stat::TemporaryStats& stats,
    const game::stat::CharacterTemporaryStatFlag& flag,
    game::stat::TemporaryStatClock::time_point now);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_SKILL_PACKET_H_
