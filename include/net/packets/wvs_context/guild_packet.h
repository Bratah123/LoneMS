#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_GUILD_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_GUILD_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "net/packet.h"
#include "world/guild/guild.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnGuildResult 0x171B250 switch values (LP 105). KMST
// GuildRes_* up to 91, then KMST - 2
enum class GuildResultType : uint8_t {
  kInputGuildName = 3,
  kCreateGuildAgree = 5,
  kInviteGuild = 7,
  kInputMark = 22,
  kCreateNewGuildBlock = 46,
  kCreateNewAllianceBlock = 47,
  kLoadGuildDone = 49,
  kFindGuildDone = 50,
  kCheckGuildNameAlreadyUsed = 52,
  kCreateGuildAgreeUnknown = 55,
  kCreateNewGuildDone = 56,
  kCreateNewGuildAlreadyJoined = 57,
  kCreateNewGuildNameAlreadyExist = 58,
  kCreateNewGuildBeginner = 59,
  kCreateNewGuildDisagree = 60,
  kCreateNewGuildUnknown = 62,
  kJoinGuildDone = 63,
  kJoinGuildAlreadyJoined = 64,
  kJoinGuildAlreadyFull = 65,
  kJoinGuildUnknownUser = 66,
  kJoinGuildNonRequestFindUser = 67,
  kJoinRequestDone = 69,
  kJoinRequestAlreadyFull = 71,
  kJoinRequestLimitTime = 72,
  kJoinRequestUnknown = 73,
  kJoinCancelRequestDone = 74,
  kWithdrawGuildDone = 75,
  kWithdrawGuildNotJoined = 76,
  kKickGuildDone = 78,
  kKickGuildNotJoined = 79,
  kRemoveGuildDone = 81,
  kRemoveGuildUnknown = 83,
  kRemoveRequestGuildDone = 84,
  kInviteGuildBlockedUser = 85,
  kInviteGuildAlreadyInvited = 86,
  kInviteGuildRejected = 87,
  kAdminCannotCreate = 88,
  kAdminCannotInvite = 89,
  kIncMaxMemberNumDone = 90,
  kIncMaxMemberNumUnknown = 91,
  kChangeLevelOrJob = 92,
  kNotifyLoginOrLogout = 93,
  kSetGradeNameDone = 94,
  kSetMemberGradeDone = 96,
  kSetMemberCommitmentDone = 98,
  kSetMarkDone = 99,
  kSetMarkUnknown = 100,
  kSetNoticeDone = 101,
  kIncPointDone = 105,
  kShowGuildRanking = 106,
  kSetGgpDone = 107,
  kSetIgpDone = 108,
  kGuildQuestNotEnoughUser = 109,
  kGuildQuestRegisterDisconnected = 110,
  kGuildQuestNoticeOrder = 111,
  kAuthkeyUpdate = 112,
  kSetSkillDone = 113,
  kSetSkillExtendUnknown = 114,
  kSetSkillLevelSetUnknown = 115,
  kSetSkillResetBattleSkill = 116,
  kUseSkillSuccess = 117,
  kUseSkillErr = 118,
  kChangeNameDone = 119,
  kChangeNameUnknown = 120,
  kChangeMasterDone = 121,
  kBlockedBehaviorCreate = 123,
  kBlockedBehaviorJoin = 124,
  kBattleSkillOpen = 125,
  kRankReflash = 127,
  kChangeMasterPinkbean = 129,
};

// OnGuildResult case 118 code, KMST GuildSkillUse_Res_* (GuildSkillErrMessage
// 0x17188C0)
enum class GuildSkillUseError : uint32_t {
  // 12173 Not enough IGP
  kNotEnoughIgp = 2,
  // 12174 Not enough GP
  kNotEnoughGgp = 3,
  // 4359 You may not use the skill yet
  kCooltime = 4,
  // 12176 This skill cannot be used
  kCannotUse = 7,
  kNotActiveSkill = 8,
  // 12157 The guild is not there
  kNoGuild = 9,
  // 12158 You are not a guild member
  kNotGuildMember = 10,
  kState = 11,
  // 12178 the mate is not logged in or is on another channel
  kNoTarget = 12,
  // 12177 Cannot be used here
  kFieldLimit = 13,
  kNoMap = 14,
  // 12175 only the guild master
  kNotMaster = 17,
  // no client case, 4364 unknown reason
  kRequirement = 19,
  // 12179 a place others cannot be summoned to
  kSummonLimit = 20,
};

// OnGuildResult case 115 u8: 0 shows 12161 (level up), any other 12165
enum class GuildSkillLevelSetError : uint8_t {
  kLevelUp = 0,
  kLevelDown = 1,
};

// LP 104 CWvsContext::OnGuildRequest 0x1718BF0 type
enum class GuildRequestPrompt : uint8_t {
  // u32 skill, u32 requester: the I Summon Thee or Guild Meet-up offer
  kSkillSummon = 41,
};

// LP 265 CUIGuildContentRank::OnPacket 0xFDE920 mode
enum class GuildContentResultMode : uint8_t {
  kInitRank = 2,
  kRedraw = 3,
  kRefreshing = 4,
};

// LP 89 GuildBBSUI::OnPacket 0xFDD580 mode
enum class GuildBbsResultMode : uint8_t {
  kLoadPages = 6,
  kLoadRecord = 7,
  kDeletedRecord = 8,
};

// GUILD_RESULT, one LP 266 entry
struct GuildSearchEntry {
  uint32_t guild_id = 0;
  uint32_t level = 0;
  std::string_view name;
  std::string_view master_name;
  uint32_t member_count = 0;
  uint32_t average_level = 0;
};

// One board entry of LP 89 mode 6 (OnLoadPages 0xFDA900)
struct GuildBbsEntry {
  uint32_t record_id = 0;
  uint32_t poster_id = 0;
  std::string_view title;
  int64_t posted_at = 0;
  uint32_t emoticon = 0;
  uint32_t reply_count = 0;
};

struct GuildBbsReplyView {
  uint32_t reply_id = 0;
  uint32_t poster_id = 0;
  int64_t posted_at = 0;
  std::string_view text;
};

// LP 89 mode 7 (OnLoadRecord 0xFDACD0)
struct GuildBbsRecordView {
  uint32_t record_id = 0;
  uint32_t poster_id = 0;
  int64_t posted_at = 0;
  std::string_view title;
  std::string_view body;
  uint32_t emoticon = 0;
  std::span<const GuildBbsReplyView> replies;
};

// A result with no body
[[nodiscard]] OutPacket GuildResultMessage(GuildResultType type);
[[nodiscard]] OutPacket CreateGuildAgree(std::string_view guild_name);
[[nodiscard]] OutPacket InviteGuild(uint32_t guild_id,
                                    std::string_view inviter_name,
                                    int32_t level, int32_t job,
                                    int32_t sub_job);
// guild nullptr when the character has none
[[nodiscard]] OutPacket LoadGuildDone(const world::guild::Guild* guild,
                                      bool join_requested);
[[nodiscard]] OutPacket FindGuildDone(const world::guild::Guild& guild);
[[nodiscard]] OutPacket CreateNewGuildDone(const world::guild::Guild& guild);
[[nodiscard]] OutPacket JoinGuildDone(uint32_t guild_id,
                                      const world::guild::GuildMemberState& m);
[[nodiscard]] OutPacket JoinRequestDone(
    uint32_t guild_id, const world::guild::GuildMemberState& request);
[[nodiscard]] OutPacket JoinCancelRequestDone(uint32_t character_id);
[[nodiscard]] OutPacket WithdrawGuildDone(uint32_t guild_id,
                                          uint32_t character_id,
                                          std::string_view name, bool kicked);
[[nodiscard]] OutPacket RemoveGuildDone(uint32_t guild_id);
// 85, 86 and 87 carry the invitee's name
[[nodiscard]] OutPacket InviteGuildRefused(GuildResultType type,
                                           std::string_view name);
[[nodiscard]] OutPacket GuildChangeLevelOrJob(uint32_t guild_id,
                                              uint32_t character_id,
                                              int32_t level, int32_t job);
[[nodiscard]] OutPacket NotifyLoginOrLogout(uint32_t guild_id,
                                            uint32_t character_id, bool online,
                                            bool alarm);
[[nodiscard]] OutPacket SetGradeNameDone(const world::guild::Guild& guild);
[[nodiscard]] OutPacket SetMemberGradeDone(uint32_t guild_id,
                                           uint32_t character_id,
                                           world::guild::GuildGrade grade);
[[nodiscard]] OutPacket SetMemberCommitmentDone(
    uint32_t guild_id, const world::guild::GuildMemberState& member);
[[nodiscard]] OutPacket SetMarkDone(const world::guild::Guild& guild);
[[nodiscard]] OutPacket SetNoticeDone(const world::guild::Guild& guild);
[[nodiscard]] OutPacket IncPointDone(const world::guild::Guild& guild);
[[nodiscard]] OutPacket SetGgpDone(const world::guild::Guild& guild);
[[nodiscard]] OutPacket SetIgpDone(uint32_t guild_id,
                                   const world::guild::GuildMemberState& m);
[[nodiscard]] OutPacket SetSkillDone(uint32_t guild_id,
                                     const world::guild::GuildSkillEntry& skill,
                                     uint32_t buyer_id);
// CP 327 type 35 refused. The client unlocks its exclusive request
[[nodiscard]] OutPacket SetSkillLevelSetUnknown(GuildSkillLevelSetError error);
[[nodiscard]] OutPacket UseGuildSkillErr(GuildSkillUseError error);
// alliance_id 0 when the guild is in no alliance
[[nodiscard]] OutPacket ChangeMasterDone(uint32_t guild_id, uint32_t old_master,
                                         uint32_t new_master,
                                         uint32_t alliance_id);
[[nodiscard]] OutPacket BattleSkillOpen(int32_t battle_sp);
[[nodiscard]] OutPacket IncMaxMemberNumDone(const world::guild::Guild& guild);
// Guilds in rank order, the first is rank 1
[[nodiscard]] OutPacket ShowGuildRanking(
    std::span<const world::guild::Guild* const> guilds);
[[nodiscard]] OutPacket RankReflash(uint16_t rank);
[[nodiscard]] OutPacket ChangeNameDone(const world::guild::Guild& guild,
                                       std::string_view changer_name);
// Case 116: 91001022-24 back to level 0
[[nodiscard]] OutPacket ResetBattleSkill(uint32_t guild_id);
// LP 104 type 41 to a member a summon skill asks
[[nodiscard]] OutPacket GuildSkillSummonRequest(int32_t skill_id,
                                                uint32_t requester_id);
// LP 265 mode 2: guilds in rank order, list 1 left empty
[[nodiscard]] OutPacket GuildContentInitRank(
    std::span<const world::guild::Guild* const> guilds);
// LP 266 CWvsContext::OnGuildSearchResult 0x16AAEE0
[[nodiscard]] OutPacket GuildSearchResult(
    std::span<const GuildSearchEntry> entries);
// LP 89 mode 6: notice nullptr when the board has none
[[nodiscard]] OutPacket GuildBbsLoadPages(const GuildBbsEntry* notice,
                                          uint32_t total,
                                          std::span<const GuildBbsEntry> page);
[[nodiscard]] OutPacket GuildBbsLoadRecord(const GuildBbsRecordView& record);
[[nodiscard]] OutPacket GuildBbsDeletedRecord();
// LP 110 CWvsContext::OnBroadcastMsg 0x16F4DE0 type 23, the Guild Megaphone
[[nodiscard]] OutPacket GuildMegaphoneBroadcast(std::string_view speaker,
                                                std::string_view text,
                                                uint8_t channel_id,
                                                bool whisper_icon);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_GUILD_PACKET_H_
