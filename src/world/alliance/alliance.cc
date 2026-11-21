#include "world/alliance/alliance.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "game/constants/social/guild_constants.h"
#include "net/packet.h"
#include "util/ascii.h"
#include "world/guild/guild.h"

namespace lonems::world::alliance {

using guild::AllianceGrade;
using guild::IsValidGuildName;

namespace {

constexpr size_t kGrade4Index = 3;
constexpr size_t kGrade5Index = 4;
// Grades 1-3 must always be named
constexpr size_t kRequiredGradeNames = 3;

}  // namespace

bool Alliance::HasGuild(const uint32_t guild_id) const {
  return std::ranges::contains(guild_ids, guild_id);
}

void Alliance::AddGuild(const uint32_t guild_id) {
  if (!HasGuild(guild_id)) {
    guild_ids.push_back(guild_id);
  }
}

void Alliance::RemoveGuild(const uint32_t guild_id) {
  std::erase(guild_ids, guild_id);
}

void Alliance::Encode(net::OutPacket& packet) const {
  packet.Encode4(id);
  packet.EncodeStr(name);
  for (const std::string& grade_name : grade_names) {
    packet.EncodeStr(grade_name);
  }
  const size_t count = std::min(guild_ids.size(), kAllianceMaxWireGuilds);
  packet.Encode1(static_cast<uint8_t>(count));
  for (size_t index = 0; index < count; ++index) {
    packet.Encode4(guild_ids[index]);
  }
  packet.Encode4(max_member_num);
  packet.EncodeStr(notice);
}

AllianceGrade GetAllianceMaxGrade(const Alliance& alliance) {
  if (alliance.grade_names[kGrade4Index].empty()) {
    return AllianceGrade::kMember1;
  }
  if (alliance.grade_names[kGrade5Index].empty()) {
    return AllianceGrade::kMember2;
  }
  return AllianceGrade::kMember3;
}

std::string_view AllianceRefusalName(const AllianceRefusal refusal) {
  switch (refusal) {
    case AllianceRefusal::kNone:
      return "";
    case AllianceRefusal::kNotGuildMaster:
      return "notGuildMaster";
    case AllianceRefusal::kInAlliance:
      return "inAlliance";
    case AllianceRefusal::kNeedPartner:
      return "needPartner";
    case AllianceRefusal::kPartnerInAlliance:
      return "partnerInAlliance";
    case AllianceRefusal::kNotEnoughMoney:
      return "notEnoughMoney";
    case AllianceRefusal::kInvalidName:
      return "invalidName";
    case AllianceRefusal::kNotAllianceMaster:
      return "notAllianceMaster";
    case AllianceRefusal::kAllianceFull:
      return "allianceFull";
    case AllianceRefusal::kUnavailable:
      return "unavailable";
  }
  return "unavailable";
}

bool IsValidAllianceName(const std::string_view name) {
  return IsValidGuildName(name);
}

bool IsValidAllianceGradeNames(
    const std::array<std::string, kAllianceGradeCount>& names) {
  for (size_t index = 0; index < names.size(); ++index) {
    const std::string& name = names[index];
    if (!util::IsPrintableAscii(name,
                                game::constants::kAllianceGradeNameMaxLength) ||
        (index < kRequiredGradeNames && name.empty())) {
      return false;
    }
  }
  return !names[kGrade4Index].empty() || names[kGrade5Index].empty();
}

}  // namespace lonems::world::alliance
