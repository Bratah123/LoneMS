#include "net/packets/wvs_context/party_skill_summon_packet.h"

#include <cstdint>
#include <string_view>
#include <utility>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

OutPacket PartySkillSummonResultInvite(const uint32_t requester_id,
                                       const std::string_view requester_name,
                                       const std::string_view field_name) {
  OutPacket packet(opcode::Server::kPartySkillSummonResult);
  packet.Encode1(std::to_underlying(PartySkillSummonResultType::kInvite));
  packet.Encode4(requester_id);
  packet.EncodeStr(requester_name);
  packet.EncodeStr(field_name);
  return packet;
}

OutPacket PartySkillSummonResultFail(const PartySkillSummonFail reason) {
  OutPacket packet(opcode::Server::kPartySkillSummonResult);
  packet.Encode1(std::to_underlying(PartySkillSummonResultType::kFail));
  packet.Encode1(std::to_underlying(reason));
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
