#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_PARTY_SKILL_SUMMON_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_PARTY_SKILL_SUMMON_PACKET_H_

#include <cstdint>
#include <string_view>

#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// CP 625 first u8, from 0x1544490 (type 0) and 0x1713F50 (type 1)
enum class PartySkillSummonRequestType : uint8_t {
  kRequest = 0,
  kAnswer = 1,
};

// CWvsContext::OnPartySkillSummonResult 0x1713F50 first u8
enum class PartySkillSummonResultType : uint8_t {
  // u32 requester id, str requester name, str field name -> YesNo 5473
  kInvite = 2,
  // u8 PartySkillSummonFail
  kFail = 3,
};

// 0x1713F50 type 3 reason, any other value shows StringPool 4364
enum class PartySkillSummonFail : uint8_t {
  // StringPool 11906
  kCannotSummonHere = 4,
  // StringPool 11907
  kMembersCannotRespond = 5,
  // StringPool 11908
  kRequesterUnavailable = 6,
};

// LP 348 type 2, answered by CP 625 type 1
[[nodiscard]] OutPacket PartySkillSummonResultInvite(
    uint32_t requester_id, std::string_view requester_name,
    std::string_view field_name);
// LP 348 type 3
[[nodiscard]] OutPacket PartySkillSummonResultFail(PartySkillSummonFail reason);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_PARTY_SKILL_SUMMON_PACKET_H_
