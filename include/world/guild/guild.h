#ifndef LONEMS_WORLD_GUILD_GUILD_H_
#define LONEMS_WORLD_GUILD_GUILD_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "game/guild/guild_mark.h"
#include "game/stat/basic_stat.h"
#include "net/packet.h"

namespace lonems::world::guild {

// GUILDMEMBER sCharacterName is a 13-byte buffer
inline constexpr size_t kGuildMemberNameSize = 13;
// GUILDDATA asGradeName holds five names, master first
inline constexpr size_t kGuildGradeCount = 5;
// 91000007-91000015 and 91001016-91001024, every skill a v162 guild can learn
inline constexpr size_t kMaxGuildSkills = 18;

// GUILDMEMBER nGrade
enum class GuildGrade : uint8_t {
  kNone = 0,
  kMaster = 1,
  kJrMaster = 2,
  kMember1 = 3,
  kMember2 = 4,
  kMember3 = 5,
};

// GUILDMEMBER nAllianceGrade, 0 outside an alliance
enum class AllianceGrade : int32_t {
  kNone = 0,
  kMaster = 1,
  kSubMaster = 2,
  kMember1 = 3,
  kMember2 = 4,
  kMember3 = 5,
};

// Master and Jr. Master may invite, kick and accept join requests
[[nodiscard]] constexpr bool IsGuildManager(const GuildGrade grade) {
  return grade == GuildGrade::kMaster || grade == GuildGrade::kJrMaster;
}

// What a guild knows about one member or join requester
struct GuildMemberState {
  uint32_t character_id = 0;
  std::string name;
  int32_t job = 0;
  int32_t level = 0;
  GuildGrade grade = GuildGrade::kMember3;
  bool online = false;
  AllianceGrade alliance_grade = AllianceGrade::kNone;
  int32_t commitment = 0;
  int32_t day_commitment = 0;
  int32_t igp = 0;
  // Unix millis of the last commitment gain, 0 = never
  int64_t commitment_inc_time = 0;

  // GUILDMEMBER 0x6B4BA0, 53 raw bytes
  void EncodeRaw(net::OutPacket& packet) const;
};

// GUILDDATA::SKILLENTRY
struct GuildSkillEntry {
  int32_t skill_id = 0;
  uint16_t level = 0;
  // Unix millis, 0 = no expiry
  int64_t date_expire = 0;
  std::string buyer_name;
  std::string extender_name;

  // SKILLENTRY::Decode 0x6C9FE0
  void Encode(net::OutPacket& packet) const;
};

// GUILDSETTING 0x6B57C0: who may ask to join
struct GuildSetting {
  bool set = false;
  uint8_t join_setting = 0;
  uint32_t join_req_level = 0;

  void Encode(net::OutPacket& packet) const;
};

// The guild a user belongs to, as its channel keeps it. Guild id 0 = none
struct GuildMembership {
  uint32_t guild_id = 0;
  GuildGrade grade = GuildGrade::kNone;
  game::guild::GuildMark mark;
  // GUILDDATA nMaxMemberNum, what a capacity raise starts from
  uint32_t max_member_num = 0;
  uint32_t alliance_id = 0;
  AllianceGrade alliance_grade = AllianceGrade::kNone;
  std::string alliance_name;
  uint32_t alliance_max_member_num = 0;
  std::array<game::stat::ApplySkill, kMaxGuildSkills> skills{};
  size_t skill_count = 0;

  [[nodiscard]] std::span<const game::stat::ApplySkill> skill_view() const {
    return std::span(skills).first(skill_count);
  }
  // The guild's level of a skill, 0 when it has none
  [[nodiscard]] int32_t GetSkillLevel(int32_t skill_id) const;
};

// Server live object for one guild (client GUILDDATA is its snapshot)
struct Guild {
  uint32_t id = 0;
  std::string name;
  std::array<std::string, kGuildGradeCount> grade_names;
  // Sorted by character id
  std::vector<GuildMemberState> members;
  std::vector<GuildMemberState> join_requests;
  uint32_t max_member_num = 0;
  uint16_t mark_bg = 0;
  uint8_t mark_bg_color = 0;
  uint16_t mark = 0;
  uint8_t mark_color = 0;
  std::string notice;
  int32_t point = 0;
  // Unix millis the points last rose, 0 = never (GUILDRANK ftIncTime)
  int64_t point_inc_time = 0;
  // A paid capacity raise is being saved (never saved)
  bool max_member_raise_pending = false;
  // GUILDDATA nRank, 1 is the top guild of the world (never saved)
  uint16_t rank = 0;
  int32_t season_point = 0;
  uint32_t alliance_id = 0;
  // The guild's place in its alliance's guild list
  uint32_t alliance_seq = 0;
  uint8_t level = 0;
  int32_t ggp = 0;
  int32_t battle_sp = 0;
  // Sorted by skill id
  std::vector<GuildSkillEntry> skills;
  GuildSetting setting;

  [[nodiscard]] GuildMemberState* FindMember(uint32_t character_id);
  [[nodiscard]] const GuildMemberState* FindMember(uint32_t character_id) const;
  [[nodiscard]] GuildMemberState* FindRequest(uint32_t character_id);
  [[nodiscard]] const GuildMemberState* master() const;
  [[nodiscard]] bool full() const { return members.size() >= max_member_num; }
  void AddMember(GuildMemberState member);
  void RemoveMember(uint32_t character_id);
  void AddRequest(GuildMemberState request);
  void RemoveRequest(uint32_t character_id);
  [[nodiscard]] GuildSkillEntry* FindSkill(int32_t skill_id);
  [[nodiscard]] const GuildSkillEntry* FindSkill(int32_t skill_id) const;
  void SetSkill(GuildSkillEntry skill);
  [[nodiscard]] int32_t GetSkillLevel(int32_t skill_id) const;

  [[nodiscard]] game::guild::GuildMark MakeGuildMark() const;
  [[nodiscard]] GuildMembership MakeMembership(uint32_t character_id) const;

  // GUILDDATA::Decode sub_6CD6A0. The master is written first, since the
  // client keeps its master at index 0 (OnGuildResult case 121)
  void Encode(net::OutPacket& packet) const;
};

// GetUsedSP 0x6C5DF0: levels of 91000007-15 and 91001016-21
[[nodiscard]] int32_t GetUsedGuildSp(const Guild& guild);
// GetUsedBattleSP 0x6C5ED0: levels of 91001022-24
[[nodiscard]] int32_t GetUsedGuildBattleSp(const Guild& guild);
// GetRemainGuildSP 0xFA45E0: 2 SP per guild level
[[nodiscard]] int32_t GetRemainGuildSp(const Guild& guild);
[[nodiscard]] bool IsGuildSkill(int32_t skill_id);
[[nodiscard]] bool IsGuildBattleSkill(int32_t skill_id);

// The name rule a guild name and grade names must pass
[[nodiscard]] bool IsValidGuildName(std::string_view name);

// Why a guild NPC request (Heracle) was refused before the service saw it
enum class GuildRefusal : uint8_t {
  kNone,
  kNotGuildMaster,
  kNotEnoughMoney,
  kInvalidName,
  kGuildFull,
  kUnavailable,
};

// The key a script sees for a refusal, empty for kNone
[[nodiscard]] std::string_view GuildRefusalName(GuildRefusal refusal);

}  // namespace lonems::world::guild

#endif  // LONEMS_WORLD_GUILD_GUILD_H_
