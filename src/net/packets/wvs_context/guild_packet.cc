#include "net/packets/wvs_context/guild_packet.h"

#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <string_view>

#include "game/constants/guild_constants.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "util/time.h"
#include "world/guild/guild.h"

namespace lonems::net::packets::wvs_context {

namespace {

using world::guild::Guild;
using world::guild::GuildMemberState;

// GUILDMEMBER ftCommitmentIncTime before any commitment (the 1900 unset)
constexpr int64_t kUnsetCommitmentFileTime = 94354848000000000;
// OnGuildResult case 121 bAlliance: 1 reads the alliance id after it
constexpr uint8_t kChangeMasterNoAlliance = 0;
constexpr uint8_t kChangeMasterInAlliance = 1;
// OnGuildResult case 106 reads one u32 before the list and never uses it
constexpr uint32_t kUnusedGuildRankingValue = 0;
// CUIGuildContentRank::OnInitRank 0xFDE790 reads a second list nothing draws
constexpr uint32_t kEmptySecondRankList = 0;
// GUILDRANK ftIncTime of a guild whose points never rose (the 1900 unset)
constexpr int64_t kUnsetRankIncFileTime = 94354848000000000;
// OnBroadcastMsg 0x16F4DE0 type, drawn as chat log type 15
constexpr uint8_t kBroadcastMsgSpeakerWorldGuildSkill = 23;
// OnBroadcastMsg splits the line at " : " and rebuilds it with 12639
constexpr std::string_view kBroadcastSpeakerFormat = "{} : {}";
// OnLoadPages 0xFDA900 has notice flag
constexpr uint8_t kBbsNoNotice = 0;
constexpr uint8_t kBbsHasNotice = 1;
// GuildBBS FILETIME of a record with no time (the 1900 unset)
constexpr int64_t kUnsetBbsFileTime = 94354848000000000;

void EncodeBbsEntry(OutPacket& packet, const GuildBbsEntry& entry) {
  packet.Encode4(entry.record_id);
  packet.Encode4(entry.poster_id);
  packet.EncodeStr(entry.title);
  packet.Encode8(static_cast<uint64_t>(
      util::ToFileTime(entry.posted_at, kUnsetBbsFileTime)));
  packet.Encode4(entry.emoticon);
  packet.Encode4(entry.reply_count);
}

OutPacket MakeResult(const GuildResultType type) {
  OutPacket packet(opcode::Server::kGuildResult);
  packet.Encode1(static_cast<uint8_t>(type));
  return packet;
}

// OnGuildResult case 49 GP table -> dword_1E27940, drawn as the level gauge
void EncodeLevelGpTable(OutPacket& packet) {
  packet.Encode4(
      static_cast<uint32_t>(game::constants::kGuildLevelGpTable.size()));
  for (const int32_t gp : game::constants::kGuildLevelGpTable) {
    packet.Encode4(static_cast<uint32_t>(gp));
  }
}

}  // namespace

OutPacket GuildResultMessage(const GuildResultType type) {
  return MakeResult(type);
}

OutPacket CreateGuildAgree(const std::string_view guild_name) {
  OutPacket packet = MakeResult(GuildResultType::kCreateGuildAgree);
  packet.EncodeStr(guild_name);
  return packet;
}

OutPacket InviteGuild(const uint32_t guild_id,
                      const std::string_view inviter_name, const int32_t level,
                      const int32_t job, const int32_t sub_job) {
  OutPacket packet = MakeResult(GuildResultType::kInviteGuild);
  packet.Encode4(guild_id);
  packet.EncodeStr(inviter_name);
  packet.Encode4(static_cast<uint32_t>(level));
  packet.Encode4(static_cast<uint32_t>(job));
  packet.Encode4(static_cast<uint32_t>(sub_job));
  return packet;
}

OutPacket LoadGuildDone(const Guild* guild, const bool join_requested) {
  OutPacket packet = MakeResult(GuildResultType::kLoadGuildDone);
  packet.Encode1(join_requested ? 1 : 0);
  packet.Encode1(guild != nullptr ? 1 : 0);
  if (guild != nullptr) {
    guild->Encode(packet);
    EncodeLevelGpTable(packet);
  }
  return packet;
}

OutPacket FindGuildDone(const Guild& guild) {
  OutPacket packet = MakeResult(GuildResultType::kFindGuildDone);
  packet.Encode4(guild.id);
  guild.Encode(packet);
  return packet;
}

OutPacket CreateNewGuildDone(const Guild& guild) {
  OutPacket packet = MakeResult(GuildResultType::kCreateNewGuildDone);
  guild.Encode(packet);
  return packet;
}

OutPacket JoinGuildDone(const uint32_t guild_id, const GuildMemberState& m) {
  OutPacket packet = MakeResult(GuildResultType::kJoinGuildDone);
  packet.Encode4(guild_id);
  packet.Encode4(m.character_id);
  m.EncodeRaw(packet);
  return packet;
}

OutPacket JoinRequestDone(const uint32_t guild_id,
                          const GuildMemberState& request) {
  OutPacket packet = MakeResult(GuildResultType::kJoinRequestDone);
  packet.Encode4(guild_id);
  packet.Encode4(request.character_id);
  request.EncodeRaw(packet);
  return packet;
}

OutPacket JoinCancelRequestDone(const uint32_t character_id) {
  OutPacket packet = MakeResult(GuildResultType::kJoinCancelRequestDone);
  packet.Encode4(character_id);
  return packet;
}

OutPacket WithdrawGuildDone(const uint32_t guild_id,
                            const uint32_t character_id,
                            const std::string_view name, const bool kicked) {
  OutPacket packet = MakeResult(kicked ? GuildResultType::kKickGuildDone
                                       : GuildResultType::kWithdrawGuildDone);
  packet.Encode4(guild_id);
  packet.Encode4(character_id);
  packet.EncodeStr(name);
  return packet;
}

OutPacket RemoveGuildDone(const uint32_t guild_id) {
  OutPacket packet = MakeResult(GuildResultType::kRemoveGuildDone);
  packet.Encode4(guild_id);
  return packet;
}

OutPacket InviteGuildRefused(const GuildResultType type,
                             const std::string_view name) {
  OutPacket packet = MakeResult(type);
  packet.EncodeStr(name);
  return packet;
}

OutPacket GuildChangeLevelOrJob(const uint32_t guild_id,
                                const uint32_t character_id,
                                const int32_t level, const int32_t job) {
  OutPacket packet = MakeResult(GuildResultType::kChangeLevelOrJob);
  packet.Encode4(guild_id);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(level));
  packet.Encode4(static_cast<uint32_t>(job));
  return packet;
}

OutPacket NotifyLoginOrLogout(const uint32_t guild_id,
                              const uint32_t character_id, const bool online,
                              const bool alarm) {
  OutPacket packet = MakeResult(GuildResultType::kNotifyLoginOrLogout);
  packet.Encode4(guild_id);
  packet.Encode4(character_id);
  packet.Encode1(online ? 1 : 0);
  packet.Encode1(alarm ? 1 : 0);
  return packet;
}

OutPacket SetGradeNameDone(const Guild& guild) {
  OutPacket packet = MakeResult(GuildResultType::kSetGradeNameDone);
  packet.Encode4(guild.id);
  for (const std::string& name : guild.grade_names) {
    packet.EncodeStr(name);
  }
  return packet;
}

OutPacket SetMemberGradeDone(const uint32_t guild_id,
                             const uint32_t character_id,
                             const world::guild::GuildGrade grade) {
  OutPacket packet = MakeResult(GuildResultType::kSetMemberGradeDone);
  packet.Encode4(guild_id);
  packet.Encode4(character_id);
  packet.Encode1(static_cast<uint8_t>(grade));
  return packet;
}

OutPacket SetMemberCommitmentDone(const uint32_t guild_id,
                                  const GuildMemberState& member) {
  OutPacket packet = MakeResult(GuildResultType::kSetMemberCommitmentDone);
  packet.Encode4(guild_id);
  packet.Encode4(member.character_id);
  packet.Encode4(static_cast<uint32_t>(member.commitment));
  packet.Encode4(static_cast<uint32_t>(member.day_commitment));
  packet.Encode4(static_cast<uint32_t>(member.igp));
  packet.Encode8(static_cast<uint64_t>(
      util::ToFileTime(member.commitment_inc_time, kUnsetCommitmentFileTime)));
  return packet;
}

OutPacket SetMarkDone(const Guild& guild) {
  OutPacket packet = MakeResult(GuildResultType::kSetMarkDone);
  packet.Encode4(guild.id);
  packet.Encode2(guild.mark_bg);
  packet.Encode1(guild.mark_bg_color);
  packet.Encode2(guild.mark);
  packet.Encode1(guild.mark_color);
  return packet;
}

OutPacket SetNoticeDone(const Guild& guild) {
  OutPacket packet = MakeResult(GuildResultType::kSetNoticeDone);
  packet.Encode4(guild.id);
  packet.EncodeStr(guild.notice);
  return packet;
}

OutPacket IncPointDone(const Guild& guild) {
  OutPacket packet = MakeResult(GuildResultType::kIncPointDone);
  packet.Encode4(guild.id);
  packet.Encode4(static_cast<uint32_t>(guild.point));
  packet.Encode4(guild.level);
  packet.Encode4(static_cast<uint32_t>(guild.ggp));
  return packet;
}

OutPacket SetGgpDone(const Guild& guild) {
  OutPacket packet = MakeResult(GuildResultType::kSetGgpDone);
  packet.Encode4(guild.id);
  packet.Encode4(static_cast<uint32_t>(guild.ggp));
  return packet;
}

OutPacket SetIgpDone(const uint32_t guild_id, const GuildMemberState& m) {
  OutPacket packet = MakeResult(GuildResultType::kSetIgpDone);
  packet.Encode4(guild_id);
  packet.Encode4(m.character_id);
  packet.Encode4(static_cast<uint32_t>(m.igp));
  return packet;
}

OutPacket SetSkillDone(const uint32_t guild_id,
                       const world::guild::GuildSkillEntry& skill,
                       const uint32_t buyer_id) {
  OutPacket packet = MakeResult(GuildResultType::kSetSkillDone);
  packet.Encode4(guild_id);
  packet.Encode4(static_cast<uint32_t>(skill.skill_id));
  packet.Encode4(buyer_id);
  skill.Encode(packet);
  return packet;
}

OutPacket SetSkillLevelSetUnknown(const GuildSkillLevelSetError error) {
  OutPacket packet = MakeResult(GuildResultType::kSetSkillLevelSetUnknown);
  packet.Encode1(static_cast<uint8_t>(error));
  return packet;
}

OutPacket UseGuildSkillErr(const GuildSkillUseError error) {
  OutPacket packet = MakeResult(GuildResultType::kUseSkillErr);
  packet.Encode4(static_cast<uint32_t>(error));
  return packet;
}

OutPacket ChangeMasterDone(const uint32_t guild_id, const uint32_t old_master,
                           const uint32_t new_master,
                           const uint32_t alliance_id) {
  OutPacket packet = MakeResult(GuildResultType::kChangeMasterDone);
  packet.Encode4(guild_id);
  packet.Encode4(old_master);
  packet.Encode4(new_master);
  if (alliance_id == 0) {
    packet.Encode1(kChangeMasterNoAlliance);
    return packet;
  }
  packet.Encode1(kChangeMasterInAlliance);
  packet.Encode4(alliance_id);
  return packet;
}

OutPacket BattleSkillOpen(const int32_t battle_sp) {
  OutPacket packet = MakeResult(GuildResultType::kBattleSkillOpen);
  packet.Encode4(static_cast<uint32_t>(battle_sp));
  return packet;
}

OutPacket IncMaxMemberNumDone(const Guild& guild) {
  OutPacket packet = MakeResult(GuildResultType::kIncMaxMemberNumDone);
  packet.Encode4(guild.id);
  packet.Encode1(static_cast<uint8_t>(guild.max_member_num));
  return packet;
}

OutPacket ShowGuildRanking(const std::span<const Guild* const> guilds) {
  OutPacket packet = MakeResult(GuildResultType::kShowGuildRanking);
  packet.Encode4(kUnusedGuildRankingValue);
  packet.Encode4(static_cast<uint32_t>(guilds.size()));
  uint16_t rank = 0;
  for (const Guild* guild : guilds) {
    packet.Encode2(++rank);
    packet.EncodeStr(guild->name);
    packet.Encode4(static_cast<uint32_t>(guild->point));
    packet.Encode4(guild->mark);
    packet.Encode4(guild->mark_color);
    packet.Encode4(guild->mark_bg);
    packet.Encode4(guild->mark_bg_color);
  }
  return packet;
}

OutPacket RankReflash(const uint16_t rank) {
  OutPacket packet = MakeResult(GuildResultType::kRankReflash);
  packet.Encode4(rank);
  return packet;
}

OutPacket ChangeNameDone(const Guild& guild,
                         const std::string_view changer_name) {
  OutPacket packet = MakeResult(GuildResultType::kChangeNameDone);
  packet.Encode4(guild.id);
  packet.EncodeStr(guild.name);
  packet.EncodeStr(changer_name);
  return packet;
}

OutPacket ResetBattleSkill(const uint32_t guild_id) {
  OutPacket packet = MakeResult(GuildResultType::kSetSkillResetBattleSkill);
  packet.Encode4(guild_id);
  return packet;
}

OutPacket GuildSkillSummonRequest(const int32_t skill_id,
                                  const uint32_t requester_id) {
  OutPacket packet(opcode::Server::kGuildRequest);
  packet.Encode1(static_cast<uint8_t>(GuildRequestPrompt::kSkillSummon));
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode4(requester_id);
  return packet;
}

OutPacket GuildContentInitRank(const std::span<const Guild* const> guilds) {
  OutPacket packet(opcode::Server::kGuildContentResult);
  packet.Encode1(static_cast<uint8_t>(GuildContentResultMode::kInitRank));
  packet.Encode4(static_cast<uint32_t>(guilds.size()));
  for (const Guild* guild : guilds) {
    packet.Encode4(guild->id);
    packet.Encode4(static_cast<uint32_t>(guild->point));
    packet.Encode8(static_cast<uint64_t>(
        util::ToFileTime(guild->point_inc_time, kUnsetRankIncFileTime)));
    packet.EncodeStr(guild->name);
  }
  packet.Encode4(kEmptySecondRankList);
  return packet;
}

OutPacket GuildSearchResult(const std::span<const GuildSearchEntry> entries) {
  OutPacket packet(opcode::Server::kGuildSearchResult);
  packet.Encode4(static_cast<uint32_t>(entries.size()));
  for (const GuildSearchEntry& entry : entries) {
    packet.Encode4(entry.guild_id);
    packet.Encode4(entry.level);
    packet.EncodeStr(entry.name);
    packet.EncodeStr(entry.master_name);
    packet.Encode4(entry.member_count);
    packet.Encode4(entry.average_level);
  }
  return packet;
}

OutPacket GuildBbsLoadPages(const GuildBbsEntry* notice, const uint32_t total,
                            const std::span<const GuildBbsEntry> page) {
  OutPacket packet(opcode::Server::kGuildBBSResult);
  packet.Encode1(static_cast<uint8_t>(GuildBbsResultMode::kLoadPages));
  if (notice == nullptr) {
    packet.Encode1(kBbsNoNotice);
  } else {
    packet.Encode1(kBbsHasNotice);
    EncodeBbsEntry(packet, *notice);
  }
  packet.Encode4(total);
  if (total > 0) {
    packet.Encode4(static_cast<uint32_t>(page.size()));
    for (const GuildBbsEntry& entry : page) {
      EncodeBbsEntry(packet, entry);
    }
  }
  return packet;
}

OutPacket GuildBbsLoadRecord(const GuildBbsRecordView& record) {
  OutPacket packet(opcode::Server::kGuildBBSResult);
  packet.Encode1(static_cast<uint8_t>(GuildBbsResultMode::kLoadRecord));
  packet.Encode4(record.record_id);
  packet.Encode4(record.poster_id);
  packet.Encode8(static_cast<uint64_t>(
      util::ToFileTime(record.posted_at, kUnsetBbsFileTime)));
  packet.EncodeStr(record.title);
  packet.EncodeStr(record.body);
  packet.Encode4(record.emoticon);
  packet.Encode4(static_cast<uint32_t>(record.replies.size()));
  for (const GuildBbsReplyView& reply : record.replies) {
    packet.Encode4(reply.reply_id);
    packet.Encode4(reply.poster_id);
    packet.Encode8(static_cast<uint64_t>(
        util::ToFileTime(reply.posted_at, kUnsetBbsFileTime)));
    packet.EncodeStr(reply.text);
  }
  return packet;
}

OutPacket GuildBbsDeletedRecord() {
  OutPacket packet(opcode::Server::kGuildBBSResult);
  packet.Encode1(static_cast<uint8_t>(GuildBbsResultMode::kDeletedRecord));
  return packet;
}

OutPacket GuildMegaphoneBroadcast(const std::string_view speaker,
                                  const std::string_view text,
                                  const uint8_t channel_id,
                                  const bool whisper_icon) {
  OutPacket packet(opcode::Server::kBroadcastMsg);
  packet.Encode1(kBroadcastMsgSpeakerWorldGuildSkill);
  packet.EncodeStr(std::format(kBroadcastSpeakerFormat, speaker, text));
  packet.Encode1(channel_id);
  packet.Encode1(whisper_icon ? 1 : 0);
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
