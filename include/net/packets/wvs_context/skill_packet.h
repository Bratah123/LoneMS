#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_SKILL_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_SKILL_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "game/character/character_data.h"
#include "game/skill/skill_level.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnChangeSkillRecordResult 0x16FF570
[[nodiscard]] OutPacket ChangeSkillRecordResult(
    std::span<const game::character::SkillRecord> skills,
    bool excl_request_sent, bool show_chat_log);

// What one CP 179 did, for CWvsContext::OnSkillLearnItemResult 0x16F0410
struct SkillLearnItemOutcome {
  uint32_t character_id = 0;
  int32_t item_id = 0;
  int32_t skill_id = 0;
  int32_t master_level = 0;
  // False when refused before the roll: the book was kept
  bool used = false;
  bool success = false;
};
// LP 72. Only the user it names unlocks, so the excl flag goes to it alone
[[nodiscard]] OutPacket SkillLearnItemResult(
    const SkillLearnItemOutcome& outcome, bool excl_request_sent);

// CWvsContext::OnWildHunterInfo 0x16DD8A0: GW_WildHunterInfo::Decode 0x6B4CC0
[[nodiscard]] OutPacket WildHunterInfo(
    const game::character::WildHunterInfo& info);

// CWvsContext::OnSetSonOfLinkedSkillResult 0x16E9F20 mode 0
[[nodiscard]] OutPacket SetSonOfLinkedSkillSuccess(
    int32_t original_skill_id, uint32_t target_character_id,
    std::string_view target_name);
// 0x16E9F20 mode 1: the target already has the copy from another owner
[[nodiscard]] OutPacket SetSonOfLinkedSkillParentAlreadyExist(
    int32_t original_skill_id, std::string_view target_name,
    std::string_view owner_name);
// 0x16E9F20 modes 2 and 4, which carry nothing more
[[nodiscard]] OutPacket SetSonOfLinkedSkillFailed(
    game::skill::SetSonOfLinkedSkillResult result, int32_t original_skill_id);

// CWvsContext::OnTemporaryStatSet 0x16F0B50, the stats in flag
[[nodiscard]] OutPacket TemporaryStatSet(
    const game::stat::SecondaryStat& secondary_stat,
    const game::stat::TemporaryStats& stats,
    const game::stat::CharacterTemporaryStatFlag& flag,
    game::stat::TemporaryStatClock::time_point now);

// CWvsContext::OnTemporaryStatReset 0x16D3660, the stats left of flag
[[nodiscard]] OutPacket TemporaryStatReset(
    const game::stat::TemporaryStats& stats,
    const game::stat::CharacterTemporaryStatFlag& flag,
    game::stat::TemporaryStatClock::time_point now);

// CWvsContext::OnSkillUseResult 0x16CF270: unlocks, 0 ends the hold
enum class SkillUseResult : uint8_t {
  kEnd = 0,
  kContinue = 1,
};
// LP 54
[[nodiscard]] OutPacket SkillUseResultPacket(SkillUseResult result);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_SKILL_PACKET_H_
