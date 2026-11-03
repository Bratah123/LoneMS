#include "net/packets/wvs_context/party_packet.h"

#include <cstdint>
#include <span>
#include <string_view>

#include "net/opcodes.h"
#include "net/packet.h"
#include "world/party/party.h"

namespace lonems::net::packets::wvs_context {

namespace {

// OnPartyResult 0x1726170 case 4: a nonzero byte drops the invite silently
constexpr uint8_t kInviteShown = 0;
// OnPartyResult 0x1726170 case 4: no optional byte for CUIFadeYesNo+312
constexpr uint8_t kInviteNoExtraFlag = 0;
// OnPartyResult 0x1726170 case 21 bPartyExists
constexpr uint8_t kPartyDisbanded = 0;
constexpr uint8_t kPartyExists = 1;
// TabPartySearch::OnPacket 0x11528D0 -> PartyCandidateMember+24, reader unknown
constexpr uint8_t kUnknownCandidateMemberByte = 0;

OutPacket PartyResult(const PartyResultType type) {
  OutPacket packet(opcode::Server::kPartyResult);
  packet.Encode1(static_cast<uint8_t>(type));
  return packet;
}

const world::party::PartyMemberState* Leader(const world::party::Party& party) {
  return party.Find(party.leader_id());
}

}  // namespace

OutPacket PartyResultMessage(const PartyResultType type) {
  return PartyResult(type);
}

OutPacket InviteParty(const uint32_t party_id,
                      const world::party::PartyMemberState& inviter) {
  OutPacket packet = PartyResult(PartyResultType::kInviteParty);
  packet.Encode4(party_id);
  packet.EncodeStr(inviter.name);
  packet.Encode4(static_cast<uint32_t>(inviter.level));
  packet.Encode4(static_cast<uint32_t>(inviter.job));
  packet.Encode4(static_cast<uint32_t>(inviter.sub_job));
  packet.Encode1(kInviteShown);
  packet.Encode1(kInviteNoExtraFlag);
  return packet;
}

OutPacket ApplyParty(const world::party::PartyMemberState& applicant) {
  OutPacket packet = PartyResult(PartyResultType::kApplyParty);
  packet.Encode4(applicant.character_id);
  packet.EncodeStr(applicant.name);
  packet.Encode4(static_cast<uint32_t>(applicant.level));
  packet.Encode4(static_cast<uint32_t>(applicant.job));
  packet.Encode4(static_cast<uint32_t>(applicant.sub_job));
  return packet;
}

OutPacket LoadPartyDone(const world::party::Party& party) {
  OutPacket packet = PartyResult(PartyResultType::kLoadPartyDone);
  packet.Encode4(party.id());
  party.EncodePartyData(packet);
  return packet;
}

OutPacket CreateNewPartyDone(const world::party::Party& party) {
  OutPacket packet = PartyResult(PartyResultType::kCreateNewPartyDone);
  packet.Encode4(party.id());
  const world::party::PartyMemberState* leader = Leader(party);
  (leader != nullptr ? leader->town_portal : world::party::TownPortal{})
      .Encode(packet);
  packet.Encode1(static_cast<uint8_t>(world::party::kAccountNotShutdown));
  packet.Encode1(party.appliable() ? 1 : 0);
  packet.EncodeStr(party.name());
  return packet;
}

OutPacket WithdrawPartyDone(const world::party::Party& party,
                            const uint32_t character_id,
                            const std::string_view name, const bool expelled) {
  OutPacket packet = PartyResult(PartyResultType::kWithdrawPartyDone);
  packet.Encode4(party.id());
  packet.Encode4(character_id);
  packet.Encode1(kPartyExists);
  packet.Encode1(expelled ? 1 : 0);
  packet.EncodeStr(name);
  party.EncodePartyData(packet);
  return packet;
}

OutPacket DisbandParty(const uint32_t party_id, const uint32_t leader_id) {
  OutPacket packet = PartyResult(PartyResultType::kWithdrawPartyDone);
  packet.Encode4(party_id);
  packet.Encode4(leader_id);
  packet.Encode1(kPartyDisbanded);
  return packet;
}

OutPacket JoinPartyDone(const world::party::Party& party,
                        const std::string_view joiner_name) {
  OutPacket packet = PartyResult(PartyResultType::kJoinPartyDone);
  packet.Encode4(party.id());
  packet.EncodeStr(joiner_name);
  party.EncodePartyData(packet);
  return packet;
}

OutPacket InvitePartySent(const std::string_view invitee_name) {
  OutPacket packet = PartyResult(PartyResultType::kInvitePartySent);
  packet.EncodeStr(invitee_name);
  return packet;
}

OutPacket ApplyPartySent(const std::string_view leader_name) {
  OutPacket packet = PartyResult(PartyResultType::kApplyPartySent);
  packet.EncodeStr(leader_name);
  return packet;
}

OutPacket ChangePartyBossDone(const uint32_t leader_id,
                              const ChangePartyBossReason reason) {
  OutPacket packet = PartyResult(PartyResultType::kChangePartyBossDone);
  packet.Encode4(leader_id);
  packet.Encode1(static_cast<uint8_t>(reason));
  return packet;
}

OutPacket UserMigration(const world::party::Party& party) {
  OutPacket packet = PartyResult(PartyResultType::kUserMigration);
  packet.Encode4(party.id());
  party.EncodePartyData(packet);
  return packet;
}

OutPacket ChangeLevelOrJob(const uint32_t character_id, const int32_t level,
                           const int32_t job) {
  OutPacket packet = PartyResult(PartyResultType::kChangeLevelOrJob);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(level));
  packet.Encode4(static_cast<uint32_t>(job));
  return packet;
}

OutPacket PartySettingDone(const world::party::Party& party) {
  OutPacket packet = PartyResult(PartyResultType::kPartySettingDone);
  packet.Encode1(party.appliable() ? 1 : 0);
  packet.EncodeStr(party.name());
  return packet;
}

OutPacket TownPortalChanged(const uint8_t slot,
                            const world::party::TownPortal& portal) {
  OutPacket packet = PartyResult(PartyResultType::kTownPortalChanged);
  packet.Encode1(slot);
  portal.Encode(packet);
  return packet;
}

OutPacket PartyMemberCandidateResult(
    const std::span<const world::party::PartyCharacter> candidates) {
  OutPacket packet(opcode::Server::kPartyMemberCandidateResult);
  packet.Encode1(static_cast<uint8_t>(candidates.size()));
  for (const world::party::PartyCharacter& candidate : candidates) {
    packet.Encode4(candidate.character_id);
    packet.EncodeStr(candidate.name);
    packet.Encode2(static_cast<uint16_t>(candidate.job));
    packet.Encode2(static_cast<uint16_t>(candidate.sub_job));
    packet.Encode1(static_cast<uint8_t>(candidate.level));
  }
  return packet;
}

OutPacket PartyCandidateResult(
    const std::span<const world::party::Party* const> parties) {
  OutPacket packet(opcode::Server::kPartyCandidateResult);
  packet.Encode1(static_cast<uint8_t>(parties.size()));
  for (const world::party::Party* party : parties) {
    const world::party::PartyMemberState* leader = Leader(*party);
    packet.Encode4(party->id());
    packet.EncodeStr(leader != nullptr ? std::string_view(leader->name) : "");
    packet.Encode1(static_cast<uint8_t>(party->average_level()));
    packet.Encode1(static_cast<uint8_t>(party->member_count()));
    packet.EncodeStr(party->name());
    packet.Encode1(static_cast<uint8_t>(party->member_count()));
    for (const auto& member : party->slots()) {
      if (!member) {
        continue;
      }
      packet.Encode4(member->character_id);
      packet.EncodeStr(member->name);
      packet.Encode2(static_cast<uint16_t>(member->job));
      packet.Encode2(static_cast<uint16_t>(member->sub_job));
      packet.Encode1(static_cast<uint8_t>(member->level));
      packet.Encode1(member->character_id == party->leader_id() ? 1 : 0);
      packet.Encode1(kUnknownCandidateMemberByte);
    }
  }
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
