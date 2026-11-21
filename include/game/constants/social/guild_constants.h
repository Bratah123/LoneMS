#ifndef LONEMS_GAME_CONSTANTS_SOCIAL_GUILD_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_SOCIAL_GUILD_CONSTANTS_H_

#include <array>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// Mesos a guild costs to create
inline constexpr int32_t kGuildCreateMoney = 5'000'000;
// Members a new guild may hold
inline constexpr uint8_t kGuildInitialMaxMembers = 50;
// Heracle raises a guild's member cap by this much for this many mesos
inline constexpr uint8_t kGuildMaxMembersStep = 10;
inline constexpr int32_t kGuildIncreaseMaxMembersMoney = 500'000;
// The member cap no raise goes past
inline constexpr uint8_t kGuildMaxMembers = 200;
// Mesos every guild emblem change costs
inline constexpr int32_t kGuildMarkMoney = 5'000'000;
// The highest guild level
inline constexpr uint8_t kGuildMaxLevel = 25;
// GP a guild needs to leave level 1, then each level adds kGuildLevelGpStep
inline constexpr int32_t kGuildFirstLevelGp = 15'000;
inline constexpr int32_t kGuildLevelGpStep = 30'000;
// GGP a skill tree reset costs
inline constexpr int32_t kGuildSkillResetGgp = 50'000;
// EXP a member gains counts as commitment and guild points, at most this
// much commitment per member per day (UTC)
inline constexpr int32_t kGuildMaxDayCommitment = 50'000;
// Percent of the commitment that becomes the guild's GGP and the member's IGP
inline constexpr int64_t kGuildGgpPerCommitmentPercent = 30;
inline constexpr int64_t kGuildIgpPerCommitmentPercent = 70;
// A member's pending commitment is reported at most this often
inline constexpr int64_t kGuildCommitmentFlushMillis = 10'000;
// The level a new guild starts at
inline constexpr uint8_t kGuildInitialLevel = 1;
// The shortest and longest guild name the server accepts
inline constexpr size_t kGuildNameMinLength = 4;
inline constexpr size_t kGuildNameMaxLength = 12;
// ask_guildname refuses a name with this many I and l letters
inline constexpr std::ptrdiff_t kGuildNameMaxLookAlikes = 4;
// The longest grade name and notice the server stores
inline constexpr size_t kGuildGradeNameMaxLength = 12;
inline constexpr size_t kGuildNoticeMaxLength = 100;
// The longest guild chat line the server relays
inline constexpr size_t kGuildChatMaxLength = 70;
// Guilds one CP 327 type 45 search lists at most
inline constexpr size_t kGuildSearchMaxResults = 200;
// The longest search text CGuildSearch sends (edit 1500)
inline constexpr size_t kGuildSearchMaxTextLength = 50;
// Guilds the ranking tab (LP 265) and the ranking dialog (case 106) list
inline constexpr size_t kGuildContentRankMaxEntries = 1000;
inline constexpr size_t kGuildRankingDialogEntries = 100;
// The longest board title, body and reply (the GuildBBSUI edits)
inline constexpr size_t kGuildBbsTitleMaxLength = 25;
inline constexpr size_t kGuildBbsBodyMaxLength = 600;
inline constexpr size_t kGuildBbsReplyMaxLength = 25;
// Records a guild board keeps and replies one record keeps
inline constexpr uint32_t kGuildBbsMaxRecords = 1000;
inline constexpr uint32_t kGuildBbsMaxReplies = 100;
// Records per board page (GuildBBSUI OnLoadPages)
inline constexpr uint32_t kGuildBbsPageSize = 10;
// A summon offer (I Summon Thee, Guild Meet-up) stays valid this long
inline constexpr int64_t kGuildSummonOfferMillis = 120'000;
// CSpeakerWorldDlg refuses a Guild Megaphone line longer than this (316)
inline constexpr size_t kGuildMegaphoneMaxLength = 60;
// The cross world party quest plays More Party Play gives back (QuestEx)
inline constexpr uint16_t kGuildMorePartyPlayQuest = 7906;
// OnGuildRequest 0x1718BF0 Yes answers: CP 327 type 37 with these ids
inline constexpr int32_t kGuildSummonAnswerISummonThee = 91002000;
inline constexpr int32_t kGuildSummonAnswerGuildMeetUp = 91002001;
// Guild Meet-up works only in Henesys and Leafre (String.wz 91001018)
inline constexpr std::array<int32_t, 2> kGuildMeetUpFields = {100000000,
                                                              240000000};

// The grade names a new guild starts with, from master to the last grade
inline constexpr std::array<const char*, 5> kGuildDefaultGradeNames = {
    "Master", "Jr. Master", "Member", "Member", "Member"};

// Mesos an alliance costs to create
inline constexpr int32_t kAllianceCreateMoney = 5'000'000;
// Guilds a new alliance may hold
inline constexpr uint32_t kAllianceInitialMaxMembers = 2;
// The most guilds an alliance may hold after every capacity raise
inline constexpr uint32_t kAllianceMaxMembers = 5;
// Mesos one more guild slot costs
inline constexpr int32_t kAllianceIncreaseMaxMembersMoney = 1'000'000;
// The longest alliance grade name and notice the server stores
inline constexpr size_t kAllianceGradeNameMaxLength = 12;
inline constexpr size_t kAllianceNoticeMaxLength = 100;
// The longest alliance chat line the server relays
inline constexpr size_t kAllianceChatMaxLength = 70;
// The grade names a new alliance starts with, from master to the last grade
inline constexpr std::array<const char*, 5> kAllianceDefaultGradeNames = {
    "Master", "Junior", "Veteran", "Regular", "New"};

// Entry n is the GP a guild of level n needs for level n + 1
constexpr std::array<int32_t, kGuildMaxLevel> MakeGuildLevelGpTable() {
  std::array<int32_t, kGuildMaxLevel> table{};
  for (size_t level = 1; level < table.size(); ++level) {
    table[level] = kGuildFirstLevelGp +
                   static_cast<int32_t>(level - 1) * kGuildLevelGpStep;
  }
  return table;
}
inline constexpr std::array<int32_t, kGuildMaxLevel> kGuildLevelGpTable =
    MakeGuildLevelGpTable();

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_SOCIAL_GUILD_CONSTANTS_H_
