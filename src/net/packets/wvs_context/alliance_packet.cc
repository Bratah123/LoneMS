#include "net/packets/wvs_context/alliance_packet.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "net/opcodes.h"
#include "net/packet.h"
#include "world/alliance/alliance.h"
#include "world/guild/guild.h"

namespace lonems::net::packets::wvs_context {

namespace {

using world::alliance::Alliance;
using world::guild::Guild;

OutPacket MakeResult(const AllianceResultType type) {
  OutPacket packet(opcode::Server::kAllianceResult);
  packet.Encode1(static_cast<uint8_t>(type));
  return packet;
}

void EncodeGuilds(OutPacket& packet,
                  const std::span<const Guild* const> guilds) {
  for (const Guild* guild : guilds) {
    guild->Encode(packet);
  }
}

}  // namespace

OutPacket AllianceReqInvite(const uint32_t inviter_id,
                            const std::string_view inviter_name,
                            const std::string_view alliance_name) {
  OutPacket packet = MakeResult(AllianceResultType::kReqInvite);
  packet.Encode4(inviter_id);
  packet.EncodeStr(inviter_name);
  packet.EncodeStr(alliance_name);
  return packet;
}

OutPacket AllianceLoadDone(const Alliance* alliance) {
  OutPacket packet = MakeResult(AllianceResultType::kLoadDone);
  packet.Encode1(alliance != nullptr ? 1 : 0);
  if (alliance != nullptr) {
    alliance->Encode(packet);
  }
  return packet;
}

OutPacket AllianceLoadGuildDone(const std::span<const Guild* const> guilds) {
  OutPacket packet = MakeResult(AllianceResultType::kLoadGuildDone);
  packet.Encode4(static_cast<uint32_t>(guilds.size()));
  EncodeGuilds(packet, guilds);
  return packet;
}

OutPacket AllianceNotifyLoginOrLogout(const uint32_t alliance_id,
                                      const uint32_t guild_id,
                                      const uint32_t character_id,
                                      const bool online, const bool alarm) {
  OutPacket packet = MakeResult(AllianceResultType::kNotifyLoginOrLogout);
  packet.Encode4(alliance_id);
  packet.Encode4(guild_id);
  packet.Encode4(character_id);
  packet.Encode1(online ? 1 : 0);
  packet.Encode1(alarm ? 1 : 0);
  return packet;
}

OutPacket AllianceCreateDone(const Alliance& alliance,
                             const std::span<const Guild* const> guilds) {
  OutPacket packet = MakeResult(AllianceResultType::kCreateDone);
  alliance.Encode(packet);
  EncodeGuilds(packet, guilds);
  return packet;
}

OutPacket AllianceWithdrawDone(const Alliance& alliance, const Guild& guild,
                               const bool kicked) {
  OutPacket packet = MakeResult(AllianceResultType::kWithdrawDone);
  alliance.Encode(packet);
  packet.Encode4(guild.id);
  guild.Encode(packet);
  packet.Encode1(kicked ? 1 : 0);
  return packet;
}

OutPacket AllianceWithdrawFailed() {
  return MakeResult(AllianceResultType::kWithdrawFailed);
}

OutPacket AllianceInviteDone(const Alliance& alliance, const Guild& guild) {
  OutPacket packet = MakeResult(AllianceResultType::kInviteDone);
  alliance.Encode(packet);
  packet.Encode4(guild.id);
  guild.Encode(packet);
  return packet;
}

OutPacket AllianceInviteFailed(const AllianceError error) {
  OutPacket packet = MakeResult(AllianceResultType::kInviteFailed);
  packet.Encode4(static_cast<uint32_t>(error));
  return packet;
}

OutPacket AllianceUpdateAllianceInfo(const Alliance& alliance) {
  OutPacket packet = MakeResult(AllianceResultType::kUpdateAllianceInfo);
  alliance.Encode(packet);
  return packet;
}

OutPacket AllianceChangeLevelOrJob(const uint32_t alliance_id,
                                   const uint32_t guild_id,
                                   const uint32_t character_id,
                                   const int32_t level, const int32_t job) {
  OutPacket packet = MakeResult(AllianceResultType::kChangeLevelOrJob);
  packet.Encode4(alliance_id);
  packet.Encode4(guild_id);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(level));
  packet.Encode4(static_cast<uint32_t>(job));
  return packet;
}

OutPacket AllianceChangeMasterDone(const uint32_t alliance_id,
                                   const uint32_t old_master,
                                   const uint32_t new_master) {
  OutPacket packet = MakeResult(AllianceResultType::kChangeMasterDone);
  packet.Encode4(alliance_id);
  packet.Encode4(old_master);
  packet.Encode4(new_master);
  return packet;
}

OutPacket AllianceSetGradeNameDone(const Alliance& alliance) {
  OutPacket packet = MakeResult(AllianceResultType::kSetGradeNameDone);
  packet.Encode4(alliance.id);
  for (const std::string& grade_name : alliance.grade_names) {
    packet.EncodeStr(grade_name);
  }
  return packet;
}

OutPacket AllianceChangeGradeDone(const uint32_t character_id,
                                  const world::guild::AllianceGrade grade) {
  OutPacket packet = MakeResult(AllianceResultType::kChangeGradeDone);
  packet.Encode4(character_id);
  packet.Encode1(static_cast<uint8_t>(grade));
  return packet;
}

OutPacket AllianceChangeGradeFail(const AllianceError error) {
  OutPacket packet = MakeResult(AllianceResultType::kChangeGradeFail);
  packet.Encode4(static_cast<uint32_t>(error));
  return packet;
}

OutPacket AllianceSetNoticeDone(const Alliance& alliance) {
  OutPacket packet = MakeResult(AllianceResultType::kSetNoticeDone);
  packet.Encode4(alliance.id);
  packet.EncodeStr(alliance.notice);
  return packet;
}

OutPacket AllianceDestroyDone(const uint32_t alliance_id) {
  OutPacket packet = MakeResult(AllianceResultType::kDestroyDone);
  packet.Encode4(alliance_id);
  return packet;
}

OutPacket AllianceUpdateGuildInfo(const uint32_t alliance_id,
                                  const Guild& guild) {
  OutPacket packet = MakeResult(AllianceResultType::kUpdateGuildInfo);
  packet.Encode4(alliance_id);
  packet.Encode4(guild.id);
  guild.Encode(packet);
  return packet;
}

OutPacket AllianceChangeNameDone(const uint32_t alliance_id,
                                 const std::string_view name,
                                 const std::string_view changer_name) {
  OutPacket packet = MakeResult(AllianceResultType::kChangeNameDone);
  packet.Encode4(alliance_id);
  packet.EncodeStr(name);
  packet.EncodeStr(changer_name);
  return packet;
}

OutPacket AllianceChangeNameFailed() {
  return MakeResult(AllianceResultType::kChangeNameFailed);
}

}  // namespace lonems::net::packets::wvs_context
