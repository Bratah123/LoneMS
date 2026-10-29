#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_ALLIANCE_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_ALLIANCE_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "net/packet.h"
#include "world/alliance/alliance.h"
#include "world/guild/guild.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnAllianceResult 0x171E520 switch values (LP 106), KMST
// AllianceRes_* + 1
enum class AllianceResultType : uint8_t {
  kReqInvite = 3,
  kLoadDone = 13,
  kLoadGuildDone = 14,
  kNotifyLoginOrLogout = 15,
  kCreateDone = 16,
  kWithdrawDone = 17,
  kWithdrawFailed = 18,
  kInviteDone = 19,
  kInviteFailed = 20,
  kUpdateAllianceInfo = 24,
  kChangeLevelOrJob = 25,
  kChangeMasterDone = 26,
  kSetGradeNameDone = 27,
  kChangeGradeDone = 28,
  kChangeGradeFail = 29,
  kSetNoticeDone = 30,
  kDestroyDone = 31,
  kUpdateGuildInfo = 32,
  kChangeNameDone = 33,
  kChangeNameFailed = 34,
};

// CWvsContext::GuildSkillErrMessage 0x17188C0 codes of cases 20 and 29
enum class AllianceError : uint32_t {
  kUnknown = 100,
  kGuildNotExist = 101,
  kGuildMasterNotInChannel = 102,
  kAlreadyInAlliance = 103,
  kMemberNotInChannel = 110,
};

[[nodiscard]] OutPacket AllianceReqInvite(uint32_t inviter_id,
                                          std::string_view inviter_name,
                                          std::string_view alliance_name);
// alliance nullptr sends "no alliance"
[[nodiscard]] OutPacket AllianceLoadDone(
    const world::alliance::Alliance* alliance);
[[nodiscard]] OutPacket AllianceLoadGuildDone(
    std::span<const world::guild::Guild* const> guilds);
[[nodiscard]] OutPacket AllianceNotifyLoginOrLogout(uint32_t alliance_id,
                                                    uint32_t guild_id,
                                                    uint32_t character_id,
                                                    bool online, bool alarm);
[[nodiscard]] OutPacket AllianceCreateDone(
    const world::alliance::Alliance& alliance,
    std::span<const world::guild::Guild* const> guilds);
[[nodiscard]] OutPacket AllianceWithdrawDone(
    const world::alliance::Alliance& alliance, const world::guild::Guild& guild,
    bool kicked);
[[nodiscard]] OutPacket AllianceWithdrawFailed();
[[nodiscard]] OutPacket AllianceInviteDone(
    const world::alliance::Alliance& alliance,
    const world::guild::Guild& guild);
[[nodiscard]] OutPacket AllianceInviteFailed(AllianceError error);
[[nodiscard]] OutPacket AllianceUpdateAllianceInfo(
    const world::alliance::Alliance& alliance);
[[nodiscard]] OutPacket AllianceChangeLevelOrJob(uint32_t alliance_id,
                                                 uint32_t guild_id,
                                                 uint32_t character_id,
                                                 int32_t level, int32_t job);
[[nodiscard]] OutPacket AllianceChangeMasterDone(uint32_t alliance_id,
                                                 uint32_t old_master,
                                                 uint32_t new_master);
[[nodiscard]] OutPacket AllianceSetGradeNameDone(
    const world::alliance::Alliance& alliance);
[[nodiscard]] OutPacket AllianceChangeGradeDone(
    uint32_t character_id, world::guild::AllianceGrade grade);
[[nodiscard]] OutPacket AllianceChangeGradeFail(AllianceError error);
[[nodiscard]] OutPacket AllianceSetNoticeDone(
    const world::alliance::Alliance& alliance);
[[nodiscard]] OutPacket AllianceDestroyDone(uint32_t alliance_id);
[[nodiscard]] OutPacket AllianceUpdateGuildInfo(
    uint32_t alliance_id, const world::guild::Guild& guild);
[[nodiscard]] OutPacket AllianceChangeNameDone(uint32_t alliance_id,
                                               std::string_view name,
                                               std::string_view changer_name);
[[nodiscard]] OutPacket AllianceChangeNameFailed();

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_ALLIANCE_PACKET_H_
