#ifndef LONEMS_DB_GUILD_REPOSITORY_H_
#define LONEMS_DB_GUILD_REPOSITORY_H_

#include <cstdint>
#include <span>
#include <tuple>
#include <vector>

#include "db/character_repository.h"
#include "db/connection.h"
#include "db/pending_money_repository.h"
#include "util/fixed_string.h"

namespace lonems::db {

inline constexpr size_t kGuildNameColumnSize = 32;
inline constexpr size_t kGuildGradeNameColumnSize = 32;
inline constexpr size_t kGuildNoticeColumnSize = 256;
inline constexpr size_t kGuildSkillNameColumnSize = 13;

struct GuildRow {
  uint32_t id = 0;
  FixedString<kGuildNameColumnSize> name;
  FixedString<kGuildGradeNameColumnSize> grade_name_1;
  FixedString<kGuildGradeNameColumnSize> grade_name_2;
  FixedString<kGuildGradeNameColumnSize> grade_name_3;
  FixedString<kGuildGradeNameColumnSize> grade_name_4;
  FixedString<kGuildGradeNameColumnSize> grade_name_5;
  uint32_t max_member_num = 0;
  uint16_t mark_bg = 0;
  uint8_t mark_bg_color = 0;
  uint16_t mark = 0;
  uint8_t mark_color = 0;
  FixedString<kGuildNoticeColumnSize> notice;
  int32_t point = 0;
  int64_t point_inc_time = 0;
  int32_t season_point = 0;
  uint32_t alliance_id = 0;
  uint32_t alliance_seq = 0;
  uint8_t level = 0;
  int32_t ggp = 0;
  int32_t battle_sp = 0;
  uint8_t join_setting_set = 0;
  uint8_t join_setting = 0;
  uint32_t join_req_level = 0;

  LONEMS_COLUMNS(id, name, grade_name_1, grade_name_2, grade_name_3,
                 grade_name_4, grade_name_5, max_member_num, mark_bg,
                 mark_bg_color, mark, mark_color, notice, point, point_inc_time,
                 season_point, alliance_id, alliance_seq, level, ggp, battle_sp,
                 join_setting_set, join_setting, join_req_level)
};

struct AllianceRow {
  uint32_t id = 0;
  FixedString<kGuildNameColumnSize> name;
  FixedString<kGuildGradeNameColumnSize> grade_name_1;
  FixedString<kGuildGradeNameColumnSize> grade_name_2;
  FixedString<kGuildGradeNameColumnSize> grade_name_3;
  FixedString<kGuildGradeNameColumnSize> grade_name_4;
  FixedString<kGuildGradeNameColumnSize> grade_name_5;
  uint32_t max_member_num = 0;
  FixedString<kGuildNoticeColumnSize> notice;

  LONEMS_COLUMNS(id, name, grade_name_1, grade_name_2, grade_name_3,
                 grade_name_4, grade_name_5, max_member_num, notice)
};

// A member with the name, job and level read from characters
struct GuildMemberRow {
  uint32_t guild_id = 0;
  uint32_t character_id = 0;
  FixedString<13> name;
  int16_t job = 0;
  uint8_t level = 0;
  uint8_t grade = 0;
  int32_t alliance_grade = 0;
  int32_t commitment = 0;
  int32_t day_commitment = 0;
  int32_t igp = 0;
  int64_t commitment_inc_time = 0;

  LONEMS_COLUMNS(guild_id, character_id, name, job, level, grade,
                 alliance_grade, commitment, day_commitment, igp,
                 commitment_inc_time)
};

struct GuildJoinRequestRow {
  uint32_t guild_id = 0;
  uint32_t character_id = 0;
  FixedString<13> name;
  int16_t job = 0;
  uint8_t level = 0;
  int64_t requested_at = 0;

  LONEMS_COLUMNS(guild_id, character_id, name, job, level, requested_at)
};

struct GuildSkillRow {
  uint32_t guild_id = 0;
  int32_t skill_id = 0;
  uint16_t level = 0;
  int64_t date_expire = 0;
  FixedString<kGuildSkillNameColumnSize> buyer_name;
  FixedString<kGuildSkillNameColumnSize> extender_name;

  LONEMS_COLUMNS(guild_id, skill_id, level, date_expire, buyer_name,
                 extender_name)
};

inline constexpr size_t kGuildBbsTitleColumnSize = 64;
inline constexpr size_t kGuildBbsBodyColumnSize = 1024;
inline constexpr size_t kGuildBbsReplyColumnSize = 64;

struct GuildBbsRecordRow {
  uint32_t record_id = 0;
  uint32_t guild_id = 0;
  uint32_t poster_id = 0;
  FixedString<kGuildBbsTitleColumnSize> title;
  FixedString<kGuildBbsBodyColumnSize> body;
  uint32_t emoticon = 0;
  uint8_t is_notice = 0;
  int64_t posted_at = 0;

  LONEMS_COLUMNS(record_id, guild_id, poster_id, title, body, emoticon,
                 is_notice, posted_at)
};

struct GuildBbsReplyRow {
  uint32_t reply_id = 0;
  uint32_t record_id = 0;
  uint32_t poster_id = 0;
  FixedString<kGuildBbsReplyColumnSize> text;
  int64_t posted_at = 0;

  LONEMS_COLUMNS(reply_id, record_id, poster_id, text, posted_at)
};

struct GuildRows {
  std::vector<GuildRow> guilds;
  std::vector<GuildMemberRow> members;
  std::vector<GuildJoinRequestRow> join_requests;
  std::vector<GuildSkillRow> skills;
  std::vector<AllianceRow> alliances;
  std::vector<GuildBbsRecordRow> bbs_records;
  std::vector<GuildBbsReplyRow> bbs_replies;
};

struct GuildAllianceRow {
  uint32_t guild_id = 0;
  uint32_t alliance_id = 0;
  uint32_t alliance_seq = 0;
};

struct GuildMemberAllianceRow {
  uint32_t character_id = 0;
  uint32_t guild_id = 0;
  int32_t alliance_grade = 0;
};

enum class GuildCreateOutcome : uint8_t {
  kCreated,
  kNameUsed,
  // A newer save of the creator is stored, so its meso fee was not saved
  kStaleCharacter,
};

[[nodiscard]] Result<GuildRows> LoadGuilds(Connection& connection,
                                           uint8_t world_id);
[[nodiscard]] Status SaveGuild(Connection& connection, uint8_t world_id,
                               const GuildRow& guild);
// Non-paid, non-alliance guild fields written on the world shard
[[nodiscard]] Status SaveGuildState(Connection& connection, uint8_t world_id,
                                    const GuildRow& guild);
[[nodiscard]] Status SaveGuildAlliance(Connection& connection, uint8_t world_id,
                                       const GuildAllianceRow& guild);
[[nodiscard]] Status DeleteGuild(Connection& connection, uint8_t world_id,
                                 uint32_t guild_id);
[[nodiscard]] Status SaveGuildMember(Connection& connection, uint8_t world_id,
                                     const GuildMemberRow& member);
[[nodiscard]] Status DeleteGuildMember(Connection& connection,
                                       uint32_t character_id);
[[nodiscard]] Status SaveGuildJoinRequest(Connection& connection,
                                          uint8_t world_id,
                                          const GuildJoinRequestRow& request);
[[nodiscard]] Status DeleteGuildJoinRequest(Connection& connection,
                                            uint32_t character_id);
[[nodiscard]] Status SaveGuildSkill(Connection& connection, uint8_t world_id,
                                    const GuildSkillRow& skill);
// True when the character is a guild's master (grade 1)
[[nodiscard]] Result<bool> IsGuildMaster(Connection& connection,
                                         uint32_t character_id);
// One transaction: the guild, its master and the creator's save with the fee.
// A refused attempt records refund in pending_money on the same connection
[[nodiscard]] Result<GuildCreateOutcome> CreateGuild(
    Connection& connection, uint8_t world_id, const GuildRow& guild,
    const GuildMemberRow& master, const CharacterRows& creator,
    const PendingMoneyRow& refund);

enum class AlliancePaidOutcome : uint8_t {
  kSaved,
  kNameUsed,
  // A newer save of the payer is stored, so its meso fee was not saved
  kStaleCharacter,
  kMissingGuild,
  kMissingAlliance,
};

[[nodiscard]] Status SaveAlliance(Connection& connection, uint8_t world_id,
                                  const AllianceRow& alliance);
// Non-paid alliance fields written on the world shard
[[nodiscard]] Status SaveAllianceState(Connection& connection, uint8_t world_id,
                                       const AllianceRow& alliance);
[[nodiscard]] Status DeleteAlliance(Connection& connection, uint8_t world_id,
                                    uint32_t alliance_id);
// One transaction: the alliance, its guilds' and members' alliance fields, and
// the creator's save with the fee. A refused attempt records refund in
// pending_money on the same connection
[[nodiscard]] Result<AlliancePaidOutcome> CreateAlliance(
    Connection& connection, uint8_t world_id, const AllianceRow& alliance,
    std::span<const GuildAllianceRow> guilds,
    std::span<const GuildMemberAllianceRow> members,
    const CharacterRows& creator, const PendingMoneyRow& refund);
// One transaction: the raised capacity and the payer's save with the fee. A
// refused attempt records refund in pending_money on the same connection
[[nodiscard]] Result<AlliancePaidOutcome> SaveAllianceCapacity(
    Connection& connection, uint8_t world_id, uint32_t alliance_id,
    uint32_t max_member_num, const CharacterRows& payer,
    const PendingMoneyRow& refund);

// What a paid guild change bought, so a rerun can tell it was applied
enum class GuildPaidChange : uint8_t {
  kMaxMemberNum,
  kMark,
};
struct GuildPaidRow {
  uint32_t guild_id = 0;
  GuildPaidChange change = GuildPaidChange::kMaxMemberNum;
  uint32_t max_member_num = 0;
  uint16_t mark_bg = 0;
  uint8_t mark_bg_color = 0;
  uint16_t mark = 0;
  uint8_t mark_color = 0;
};
// One transaction: the paid guild column(s) and the payer's save with the fee.
// A refused attempt records refund in pending_money on the same connection
[[nodiscard]] Result<AlliancePaidOutcome> SaveGuildPaid(
    Connection& connection, uint8_t world_id, const GuildPaidRow& paid,
    const CharacterRows& payer, const PendingMoneyRow& refund);

[[nodiscard]] Status SaveGuildBbsRecord(Connection& connection,
                                        uint8_t world_id,
                                        const GuildBbsRecordRow& record);
[[nodiscard]] Status DeleteGuildBbsRecord(Connection& connection,
                                          uint8_t world_id, uint32_t record_id);
[[nodiscard]] Status SaveGuildBbsReply(Connection& connection, uint8_t world_id,
                                       const GuildBbsReplyRow& reply);
[[nodiscard]] Status DeleteGuildBbsReply(Connection& connection,
                                         uint8_t world_id, uint32_t reply_id);

}  // namespace lonems::db

#endif  // LONEMS_DB_GUILD_REPOSITORY_H_
