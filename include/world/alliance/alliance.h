#ifndef LONEMS_WORLD_ALLIANCE_ALLIANCE_H_
#define LONEMS_WORLD_ALLIANCE_ALLIANCE_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "net/packet.h"
#include "world/guild/guild.h"

namespace lonems::world::alliance {

// ALLIANCEDATA asGradeName holds five names, master first
inline constexpr size_t kAllianceGradeCount = 5;
// ALLIANCEDATA adwGuildID is counted by a u8
inline constexpr size_t kAllianceMaxWireGuilds = 255;

enum class AlliancePhase : uint8_t {
  // Its creation is being written
  kCreating,
  kFormed,
  // A paid capacity raise is being written
  kRaising,
};

// Server live object for one alliance (client ALLIANCEDATA is its snapshot)
struct Alliance {
  uint32_t id = 0;
  std::string name;
  std::array<std::string, kAllianceGradeCount> grade_names;
  // Member guilds in the order they joined
  std::vector<uint32_t> guild_ids;
  uint32_t max_member_num = 0;
  std::string notice;
  AlliancePhase phase = AlliancePhase::kFormed;

  [[nodiscard]] bool creating() const {
    return phase == AlliancePhase::kCreating;
  }
  [[nodiscard]] bool raising() const {
    return phase == AlliancePhase::kRaising;
  }
  [[nodiscard]] bool full() const { return guild_ids.size() >= max_member_num; }
  [[nodiscard]] bool HasGuild(uint32_t guild_id) const;
  void AddGuild(uint32_t guild_id);
  void RemoveGuild(uint32_t guild_id);

  // ALLIANCEDATA::Decode 0x6CA180
  void Encode(net::OutPacket& packet) const;
};

// Why the alliance NPC refused a request, kNone when it was sent
enum class AllianceRefusal : uint8_t {
  kNone,
  kNotGuildMaster,
  kInAlliance,
  // The party must be this user and one other guild master in the field
  kNeedPartner,
  kPartnerInAlliance,
  kNotEnoughMoney,
  kInvalidName,
  kNotAllianceMaster,
  kAllianceFull,
  kUnavailable,
};

// The key a script sees for a refusal, empty for kNone
[[nodiscard]] std::string_view AllianceRefusalName(AllianceRefusal refusal);

// GetAllianceMaxGradeNum 0x1717D40: grades 4 and 5 exist while named
[[nodiscard]] guild::AllianceGrade GetAllianceMaxGrade(
    const Alliance& alliance);

// The name rule an alliance name must pass, the same as a guild name
[[nodiscard]] bool IsValidAllianceName(std::string_view name);

// CGuildUnionConfigDlg::OnChangeGradeName 0xFBF0C0: grades 1-3 named, no gaps
[[nodiscard]] bool IsValidAllianceGradeNames(
    const std::array<std::string, kAllianceGradeCount>& names);

}  // namespace lonems::world::alliance

#endif  // LONEMS_WORLD_ALLIANCE_ALLIANCE_H_
