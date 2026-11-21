#include "world/guild/guild.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/new_character.h"
#include "game/constants/social/guild_constants.h"
#include "game/guild/guild_mark.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "net/packet.h"
#include "util/time.h"

namespace lonems::world::guild {

namespace {

using game::skill::SkillId;
using game::skill::SkillIdValue;

// SKILLENTRY ftDateExpire of a skill with no expiry, 1900-01-01 as case 116
constexpr int64_t kUnsetSkillFileTime = 94354848000000000;
// GUILDMEMBER ftCommitmentIncTime before any commitment (the 1900 unset)
constexpr int64_t kUnsetCommitmentFileTime = 94354848000000000;
// GetRemainGuildSP 0xFA45E0: SP per guild level
constexpr int32_t kGuildSpPerLevel = 2;

struct SkillRange {
  SkillId first;
  SkillId last;

  [[nodiscard]] bool Contains(const int32_t skill_id) const {
    return skill_id >= SkillIdValue(first) && skill_id <= SkillIdValue(last);
  }
};

// GetUsedSP 0x6C5DF0
constexpr std::array<SkillRange, 2> kGuildSpRanges = {
    SkillRange{.first = SkillId::kGuildPointAccrual,
               .last = SkillId::kGuildFearless},
    SkillRange{.first = SkillId::kGuildOnMyWay,
               .last = SkillId::kGuildMorePartyPlay}};
// GetUsedBattleSP 0x6C5ED0
constexpr SkillRange kGuildBattleRange{.first = SkillId::kGuildBossSlayers,
                                       .last = SkillId::kGuildForTheGuild};

template <typename Vector>
auto FindById(Vector& members, const uint32_t character_id) {
  const auto found = std::ranges::lower_bound(members, character_id, {},
                                              &GuildMemberState::character_id);
  return found != members.end() && found->character_id == character_id
             ? &*found
             : nullptr;
}

void InsertSorted(std::vector<GuildMemberState>& members,
                  GuildMemberState member) {
  const auto at = std::ranges::lower_bound(members, member.character_id, {},
                                           &GuildMemberState::character_id);
  if (at != members.end() && at->character_id == member.character_id) {
    *at = std::move(member);
    return;
  }
  members.insert(at, std::move(member));
}

void EraseSorted(std::vector<GuildMemberState>& members,
                 const uint32_t character_id) {
  const auto at = std::ranges::lower_bound(members, character_id, {},
                                           &GuildMemberState::character_id);
  if (at != members.end() && at->character_id == character_id) {
    members.erase(at);
  }
}

// GUILDDATA::Decode reads u16 n, the n ids, then the n GUILDMEMBERs. The
// member first_id (0 = none) goes first
void EncodeMembers(net::OutPacket& packet,
                   const std::span<const GuildMemberState> members,
                   const uint32_t first_id) {
  const auto first =
      std::ranges::find(members, first_id, &GuildMemberState::character_id);
  const bool has_first = first_id != 0 && first != members.end();
  packet.Encode2(static_cast<uint16_t>(members.size()));
  if (has_first) {
    packet.Encode4(first->character_id);
  }
  for (const GuildMemberState& member : members) {
    if (!has_first || &member != &*first) {
      packet.Encode4(member.character_id);
    }
  }
  if (has_first) {
    first->EncodeRaw(packet);
  }
  for (const GuildMemberState& member : members) {
    if (!has_first || &member != &*first) {
      member.EncodeRaw(packet);
    }
  }
}

}  // namespace

void GuildMemberState::EncodeRaw(net::OutPacket& packet) const {
  packet.EncodeFixedStr(name, kGuildMemberNameSize);
  packet.Encode4(static_cast<uint32_t>(job));
  packet.Encode4(static_cast<uint32_t>(level));
  packet.Encode4(static_cast<uint32_t>(grade));
  packet.Encode4(online ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(alliance_grade));
  packet.Encode4(static_cast<uint32_t>(commitment));
  packet.Encode4(static_cast<uint32_t>(day_commitment));
  packet.Encode4(static_cast<uint32_t>(igp));
  packet.Encode8(static_cast<uint64_t>(
      util::ToFileTime(commitment_inc_time, kUnsetCommitmentFileTime)));
}

void GuildSkillEntry::Encode(net::OutPacket& packet) const {
  packet.Encode2(level);
  packet.Encode8(static_cast<uint64_t>(
      util::ToFileTime(date_expire, kUnsetSkillFileTime)));
  packet.EncodeStr(buyer_name);
  packet.EncodeStr(extender_name);
}

void GuildSetting::Encode(net::OutPacket& packet) const {
  packet.Encode1(set ? 1 : 0);
  if (set) {
    packet.Encode1(join_setting);
    packet.Encode4(join_req_level);
  }
}

int32_t GuildMembership::GetSkillLevel(const int32_t skill_id) const {
  for (const game::stat::ApplySkill& skill : skill_view()) {
    if (skill.skill_id == skill_id) {
      return skill.level;
    }
  }
  return 0;
}

GuildMemberState* Guild::FindMember(const uint32_t character_id) {
  return FindById(members, character_id);
}

const GuildMemberState* Guild::FindMember(const uint32_t character_id) const {
  return FindById(members, character_id);
}

GuildMemberState* Guild::FindRequest(const uint32_t character_id) {
  return FindById(join_requests, character_id);
}

const GuildMemberState* Guild::master() const {
  const auto found =
      std::ranges::find(members, GuildGrade::kMaster, &GuildMemberState::grade);
  return found == members.end() ? nullptr : &*found;
}

void Guild::AddMember(GuildMemberState member) {
  InsertSorted(members, std::move(member));
}

void Guild::RemoveMember(const uint32_t character_id) {
  EraseSorted(members, character_id);
}

void Guild::AddRequest(GuildMemberState request) {
  InsertSorted(join_requests, std::move(request));
}

void Guild::RemoveRequest(const uint32_t character_id) {
  EraseSorted(join_requests, character_id);
}

GuildSkillEntry* Guild::FindSkill(const int32_t skill_id) {
  const auto found = std::ranges::lower_bound(skills, skill_id, {},
                                              &GuildSkillEntry::skill_id);
  return found != skills.end() && found->skill_id == skill_id ? &*found
                                                              : nullptr;
}

const GuildSkillEntry* Guild::FindSkill(const int32_t skill_id) const {
  const auto found = std::ranges::lower_bound(skills, skill_id, {},
                                              &GuildSkillEntry::skill_id);
  return found != skills.end() && found->skill_id == skill_id ? &*found
                                                              : nullptr;
}

void Guild::SetSkill(GuildSkillEntry skill) {
  const auto at = std::ranges::lower_bound(skills, skill.skill_id, {},
                                           &GuildSkillEntry::skill_id);
  if (at != skills.end() && at->skill_id == skill.skill_id) {
    *at = std::move(skill);
    return;
  }
  skills.insert(at, std::move(skill));
}

int32_t Guild::GetSkillLevel(const int32_t skill_id) const {
  const GuildSkillEntry* skill = FindSkill(skill_id);
  return skill == nullptr ? 0 : skill->level;
}

game::guild::GuildMark Guild::MakeGuildMark() const {
  return game::guild::GuildMark{.guild_name = name,
                                .mark_bg = mark_bg,
                                .mark_bg_color = mark_bg_color,
                                .mark = mark,
                                .mark_color = mark_color};
}

GuildMembership Guild::MakeMembership(const uint32_t character_id) const {
  GuildMembership membership;
  const GuildMemberState* member = FindMember(character_id);
  if (member == nullptr) {
    return membership;
  }
  membership.guild_id = id;
  membership.grade = member->grade;
  membership.mark = MakeGuildMark();
  membership.max_member_num = max_member_num;
  membership.alliance_id = alliance_id;
  membership.alliance_grade = member->alliance_grade;
  for (const GuildSkillEntry& skill : skills) {
    if (skill.level > 0 && membership.skill_count < kMaxGuildSkills) {
      membership.skills[membership.skill_count++] = game::stat::ApplySkill{
          .skill_id = skill.skill_id, .level = skill.level};
    }
  }
  return membership;
}

void Guild::Encode(net::OutPacket& packet) const {
  packet.Encode4(id);
  packet.EncodeStr(name);
  for (const std::string& grade_name : grade_names) {
    packet.EncodeStr(grade_name);
  }
  const GuildMemberState* guild_master = master();
  EncodeMembers(packet, members,
                guild_master == nullptr ? 0 : guild_master->character_id);
  EncodeMembers(packet, join_requests, 0);
  packet.Encode4(max_member_num);
  packet.Encode2(mark_bg);
  packet.Encode1(mark_bg_color);
  packet.Encode2(mark);
  packet.Encode1(mark_color);
  packet.EncodeStr(notice);
  packet.Encode4(static_cast<uint32_t>(point));
  packet.Encode4(static_cast<uint32_t>(season_point));
  packet.Encode4(alliance_id);
  packet.Encode1(level);
  packet.Encode2(rank);
  packet.Encode4(static_cast<uint32_t>(ggp));
  packet.Encode2(static_cast<uint16_t>(skills.size()));
  for (const GuildSkillEntry& skill : skills) {
    packet.Encode4(static_cast<uint32_t>(skill.skill_id));
    skill.Encode(packet);
  }
  setting.Encode(packet);
}

int32_t GetUsedGuildSp(const Guild& guild) {
  int32_t used = 0;
  for (const GuildSkillEntry& skill : guild.skills) {
    if (std::ranges::any_of(kGuildSpRanges, [&](const SkillRange& range) {
          return range.Contains(skill.skill_id);
        })) {
      used += skill.level;
    }
  }
  return used;
}

int32_t GetUsedGuildBattleSp(const Guild& guild) {
  int32_t used = 0;
  for (const GuildSkillEntry& skill : guild.skills) {
    if (kGuildBattleRange.Contains(skill.skill_id)) {
      used += skill.level;
    }
  }
  return used;
}

int32_t GetRemainGuildSp(const Guild& guild) {
  return kGuildSpPerLevel * guild.level - GetUsedGuildSp(guild);
}

bool IsGuildSkill(const int32_t skill_id) {
  return std::ranges::any_of(kGuildSpRanges, [&](const SkillRange& range) {
    return range.Contains(skill_id);
  });
}

bool IsGuildBattleSkill(const int32_t skill_id) {
  return kGuildBattleRange.Contains(skill_id);
}

// ask_guildname 0x15EAC70 and IsValidCharacterName 0xD3F460 (a3 = 1)
std::string_view GuildRefusalName(const GuildRefusal refusal) {
  switch (refusal) {
    case GuildRefusal::kNone:
      return "";
    case GuildRefusal::kNotGuildMaster:
      return "notGuildMaster";
    case GuildRefusal::kNotEnoughMoney:
      return "notEnoughMoney";
    case GuildRefusal::kInvalidName:
      return "invalidName";
    case GuildRefusal::kGuildFull:
      return "guildFull";
    case GuildRefusal::kUnavailable:
      return "unavailable";
  }
  return "unavailable";
}

bool IsValidGuildName(const std::string_view name) {
  const auto look_alikes = std::ranges::count_if(
      name, [](const char c) { return c == 'I' || c == 'l'; });
  return name.size() >= game::constants::kGuildNameMinLength &&
         name.size() <= game::constants::kGuildNameMaxLength &&
         look_alikes < game::constants::kGuildNameMaxLookAlikes &&
         game::character::IsValidCharacterName(name);
}

}  // namespace lonems::world::guild
