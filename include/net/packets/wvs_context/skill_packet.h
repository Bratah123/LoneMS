#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_SKILL_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_SKILL_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "game/character/character_data.h"
#include "game/skill/heroes/phantom/steal.h"
#include "game/skill/skill_level.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnChangeSkillRecordResult 0x16FF570
[[nodiscard]] OutPacket ChangeSkillRecordResult(
    const game::character::CharacterData& character,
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

// LP 73 CWvsContext::OnSkillResetItemResult 0x16D9450, local user only
[[nodiscard]] OutPacket SkillResetItemResult(uint32_t character_id,
                                             bool success);
// LP 74 CWvsContext::OnAbilityResetItemResult 0x16D9560, local user only
[[nodiscard]] OutPacket AbilityResetItemResult(uint32_t character_id,
                                               bool success);
// LP 249 CWvsContext::OnHyperSkillResetResult 0x16D6CD0, local user only
[[nodiscard]] OutPacket HyperSkillResetResult(uint32_t character_id,
                                              bool success);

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

// 0x16F204D last u32 bit 0 fires the attack parked at CUserLocal+55280
enum class QueuedSkillRecast : uint32_t {
  kNone = 0,
  kRecast = 1,
};

// CWvsContext::OnTemporaryStatSet 0x16F0B50, the stats in flag
[[nodiscard]] OutPacket TemporaryStatSet(
    const game::stat::SecondaryStat& secondary_stat,
    const game::stat::TemporaryStats& stats,
    const game::stat::CharacterTemporaryStatFlag& flag,
    game::stat::TemporaryStatClock::time_point now,
    QueuedSkillRecast recast = QueuedSkillRecast::kNone);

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

// CWvsContext::OnResultStealSkillList 0x16DF350, a result other than kSuccess
[[nodiscard]] OutPacket ResultStealSkillListRefused(
    uint32_t target_character_id, game::skill::StealSkillListResult result);
// 0x16DF350 result 4: the target's job and the skills it may lose
[[nodiscard]] OutPacket ResultStealSkillList(uint32_t target_character_id,
                                             int32_t target_job,
                                             std::span<const int32_t> skills);

// CWvsContext::OnChangeStealMemoryResult 0x16DEA40 type 0
struct StealMemorySet {
  int32_t job_level = 0;
  int32_t slot = 0;
  int32_t skill_id = 0;
  int32_t level = 0;
  int32_t master_level = 0;
};
[[nodiscard]] OutPacket ChangeStealMemorySet(const StealMemorySet& set);
// 0x16DEA40 types 1 and 2, a notice and the steal window closed
[[nodiscard]] OutPacket ChangeStealMemoryRefused(
    game::skill::ChangeStealMemoryType type);
// 0x16DEA40 type 3, CharacterData::RemoveStealMemory 0x16D9C90
[[nodiscard]] OutPacket ChangeStealMemoryRemove(int32_t job_level,
                                                int32_t slot);
// 0x16DEA40 type 5, sent with no request: excl_reset stays 0
[[nodiscard]] OutPacket ChangeStealMemoryClearAll();

// CWvsContext::OnResultSetStealSkill 0x16D3560, stolen 0 erases the key
[[nodiscard]] OutPacket ResultSetStealSkill(int32_t memory_skill_id,
                                            int32_t stolen_skill_id);

// CWvsContext::FunckeySetByScriptOnSkill 0x16D6970, which sends CP 346
[[nodiscard]] OutPacket FunckeySetByScript(int32_t skill_id, uint32_t key);
// CWvsContext::FunckeyResetByScriptOnSkill 0x16CD240: every key of the skill
[[nodiscard]] OutPacket FunckeyResetByScript(int32_t skill_id);

// CWvsContext::OnResetOnStateForOnOffSkill 0x16681C0 reads nothing
[[nodiscard]] OutPacket ResetOnStateForOnOffSkill();
// CWvsContext::OnSetOffStateForOnOffSkill 0x1682420: u32 skill
[[nodiscard]] OutPacket SetOffStateForOnOffSkill(int32_t skill_id);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_SKILL_PACKET_H_
