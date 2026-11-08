#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_ZERO_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_ZERO_PACKET_H_

#include <cstdint>

#include "game/character/character_data.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// LP 192, CWvsContext::OnZeroInfo 0x16EF8A0: the zero_info fields named
[[nodiscard]] OutPacket ZeroInfo(const game::character::ZeroInfo& zero_info,
                                 uint16_t fields);
// LP 193, CWvsContext::OnZeroWP 0x16D4440 -> GW_CharacterStat nWP
[[nodiscard]] OutPacket ZeroWp(int32_t wp);
// LP 194, CWvsContext::OnZeroInfoSubHP 0x16EF9D0: applied when beta matches
[[nodiscard]] OutPacket ZeroInfoSubHp(bool is_beta, int32_t sub_hp);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_ZERO_PACKET_H_
