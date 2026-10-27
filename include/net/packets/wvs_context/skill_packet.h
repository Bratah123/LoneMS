#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_SKILL_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_SKILL_PACKET_H_

#include <span>

#include "game/character/character_data.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnChangeSkillRecordResult 0x16FF570
[[nodiscard]] OutPacket ChangeSkillRecordResult(
    std::span<const game::character::SkillRecord> skills,
    bool excl_request_sent, bool show_chat_log);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_SKILL_PACKET_H_
