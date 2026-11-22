#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_PARTY_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_PARTY_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "net/packet.h"
#include "world/party/party.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnPartyResult 0x1726170 switch values (LP 93)
enum class PartyResultType : uint8_t {
  kInviteParty = 4,
  kInviteIntrusion = 5,
  kApplyParty = 8,
  kLoadPartyDone = 15,
  kCreateNewPartyDone = 16,
  kCreateNewPartyAlreadyJoined = 17,
  kCreateNewPartyBeginner = 18,
  kWithdrawPartyDone = 21,
  kWithdrawPartyNotJoined = 22,
  kJoinPartyDone = 24,
  kJoinPartyDone2 = 25,
  kJoinPartyAlreadyJoined = 26,
  kJoinPartyAlreadyFull = 27,
  kJoinPartyOverDesiredSize = 28,
  kInvitePartySent = 33,
  kInviteIntrusionSent = 39,
  kKickPartyFieldLimit = 46,
  kChangePartyBossDone = 48,
  kChangePartyBossNotSameField = 49,
  kChangePartyBossNoMemberInSameField = 50,
  kChangePartyBossNotSameChannel = 51,
  kAdminCannotCreate = 53,
  kInAnotherWorld = 55,
  kInAnotherChannelUnknownUser = 56,
  kUserMigration = 57,
  kChangeLevelOrJob = 58,
  kUpdateShutdownStatus = 59,
  kSetAppliable = 60,
  kSetAppliableFailed = 61,
  kSuccessToSelectPqReward = 62,
  kFailToSelectPqReward = 63,
  kReceivePqReward = 64,
  kFailToRequestPqReward = 65,
  kCanNotInThisField = 66,
  kApplyPartySent = 67,
  kFoundPossibleMember = 75,
  kFoundPossibleParty = 76,
  kPartySettingDone = 77,
  kLoadStarGradeResult = 78,
  kLoadStarGradeResult2 = 79,
  kTownPortalChanged = 81,
  kAdverNotiChange = 114,
  kAdverNotiRemove = 115,
  kAdverNotiGetAll = 116,
  kAdverNotiApply = 117,
  kAdverNotiResultApply = 118,
  kAdverNotiAddFail = 119,
};

// CWvsContext::OnPartyResult 0x1726170 case 48 nReason (4836 / 4837)
enum class ChangePartyBossReason : uint8_t {
  kChanged = 0,
  kBossDisconnected = 1,
};

// A result with no body (messages such as 375, 376, 377)
[[nodiscard]] OutPacket PartyResultMessage(PartyResultType type);

// Case 4: the invite the invitee sees
[[nodiscard]] OutPacket InviteParty(
    uint32_t party_id, const world::party::PartyMemberState& inviter);
// Case 8: an application the leader sees
[[nodiscard]] OutPacket ApplyParty(
    const world::party::PartyMemberState& applicant);
[[nodiscard]] OutPacket LoadPartyDone(const world::party::Party& party);
[[nodiscard]] OutPacket CreateNewPartyDone(const world::party::Party& party);
[[nodiscard]] OutPacket WithdrawPartyDone(const world::party::Party& party,
                                          uint32_t character_id,
                                          std::string_view name, bool expelled);
[[nodiscard]] OutPacket DisbandParty(uint32_t party_id, uint32_t leader_id);
[[nodiscard]] OutPacket JoinPartyDone(const world::party::Party& party,
                                      std::string_view joiner_name);
// Cases 33 and 67 show a notice with the other side's name
[[nodiscard]] OutPacket InvitePartySent(std::string_view invitee_name);
[[nodiscard]] OutPacket ApplyPartySent(std::string_view leader_name);
[[nodiscard]] OutPacket ChangePartyBossDone(uint32_t leader_id,
                                            ChangePartyBossReason reason);
[[nodiscard]] OutPacket UserMigration(const world::party::Party& party);
[[nodiscard]] OutPacket ChangeLevelOrJob(uint32_t character_id, int32_t level,
                                         int32_t job);
[[nodiscard]] OutPacket PartySettingDone(const world::party::Party& party);
[[nodiscard]] OutPacket TownPortalChanged(
    uint8_t slot, const world::party::TownPortal& portal);

// LP 94 CWvsContext::OnPartyMemberCandidateResult 0x1722670
[[nodiscard]] OutPacket PartyMemberCandidateResult(
    std::span<const world::party::PartyCharacter> candidates);
// LP 95 CWvsContext::OnPartyCandidateResult 0x1723CC0
[[nodiscard]] OutPacket PartyCandidateResult(
    std::span<const world::party::Party* const> parties);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_PARTY_PACKET_H_
