#include "net/packets/wvs_context/skill_packet.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "game/character/character_data.h"
#include "game/item/item.h"
#include "game/skill/heroes/phantom/steal.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "util/time.h"

namespace lonems::net::packets::wvs_context {

namespace {

// 0x16FF570 byte 3: set only for linked skills, which nothing sends yet
constexpr bool kNotLinkedSkill = false;
// 0x16FF570 trailer -> CUserLocal::SetSecondaryStatChangedPoint, not traced
constexpr uint8_t kUnknownSkillSecondaryStatChangedPoint = 0;
// A skill without an expiry, as in CharacterData's skill block
constexpr int64_t kPermanentSkillFileTime = 150842304000000000;
// 0x16F0B50 u16 after DecodeForLocal, the delay the stats apply after
constexpr uint16_t kTemporaryStatSetDelay = 0;
// CUIToolTip::SetToolTip_Skill 0x1390689 reads the Vol D'Ame nSubID
enum class VolDAmeSubId : uint8_t {
  kNone = 0,
  kReflect = 1,
  kInvincibility = 2,
  kAbsorb = 3,
  kAttack = 4,
};
// CWvsContext::OnTemporaryStatSet 0x16F0F7D takes the full view update at zero
constexpr uint8_t kFullTemporaryStatViewUpdate = 0;
// CWvsContext::OnTemporaryStatSet 0x16F1581 skips the extra Combo Attack set
constexpr uint8_t kNoExtraComboAttackSet = 0;
// Each steal answer's first byte: SetExclRequestSent(0) when set
constexpr bool kStealExclReset = true;
// A steal result no request asked for leaves the exclusive flag alone
constexpr bool kStealUnrequestedExclReset = false;
// OnFunckeySetByScript 0x16DBDC0: 1 runs FunckeySetByScriptOnSkill
constexpr uint8_t kFunckeySetMode = 1;
// 0x16DBDC0: 0 runs FunckeyResetByScriptOnSkill 0x16CD240
constexpr uint8_t kFunckeyResetMode = 0;

[[nodiscard]] VolDAmeSubId GetVolDAmeSubId(
    const game::stat::TemporaryStats& stats,
    const game::stat::CharacterTemporaryStatFlag& flag) {
  using Cts = game::stat::CharacterTemporaryStat;
  static constexpr auto kStolenBuffs =
      std::to_array<std::pair<Cts, VolDAmeSubId>>({
          {Cts::kPowerGuard, VolDAmeSubId::kReflect},
          {Cts::kNotDamaged, VolDAmeSubId::kInvincibility},
          {Cts::kDamAbsorbShield, VolDAmeSubId::kAbsorb},
          {Cts::kEPAD, VolDAmeSubId::kAttack},
      });
  for (const auto& [stat, sub_id] : kStolenBuffs) {
    if (flag.Test(stat) &&
        stats.GetReason(stat) ==
            game::skill::SkillIdValue(game::skill::SkillId::kPhantom4VolDAme)) {
      // Every view entry in the packet receives the same sub ID
      game::stat::CharacterTemporaryStatFlag stolen_buff;
      stolen_buff.Set(stat);
      return flag == stolen_buff ? sub_id : VolDAmeSubId::kNone;
    }
  }
  return VolDAmeSubId::kNone;
}

}  // namespace

OutPacket WildHunterInfo(const game::character::WildHunterInfo& info) {
  OutPacket packet(opcode::Server::kWildHunterInfo);
  info.Encode(packet);
  return packet;
}

OutPacket ChangeSkillRecordResult(
    const game::character::CharacterData& character,
    const std::span<const game::character::SkillRecord> skills,
    const bool excl_request_sent, const bool show_chat_log) {
  OutPacket packet(opcode::Server::kChangeSkillRecordResult);
  packet.Encode1(excl_request_sent ? 1 : 0);
  packet.Encode1(show_chat_log ? 1 : 0);
  packet.Encode1(kNotLinkedSkill ? 1 : 0);
  packet.Encode2(static_cast<uint16_t>(skills.size()));
  for (const game::character::SkillRecord& skill : skills) {
    packet.Encode4(static_cast<uint32_t>(skill.skill_id));
    packet.Encode4(static_cast<uint32_t>(
        game::skill::GetSkillRecordValue(character, skill)));
    packet.Encode4(static_cast<uint32_t>(skill.master_level));
    packet.Encode8(static_cast<uint64_t>(
        skill.date_expire == 0
            ? kPermanentSkillFileTime
            : util::UnixMillisToFileTime(skill.date_expire)));
  }
  packet.Encode1(kUnknownSkillSecondaryStatChangedPoint);
  return packet;
}

namespace {

// 0x16D9450 / 0x16D9560 / 0x16D6CD0 first u8: SetExclRequestSent(0) if set
constexpr uint8_t kResetItemResultUnlocks = 1;

OutPacket ResetItemResult(const opcode::Server opcode,
                          const uint32_t character_id, const bool success) {
  OutPacket packet(opcode);
  packet.Encode1(kResetItemResultUnlocks);
  packet.Encode4(character_id);
  packet.Encode1(success ? 1 : 0);
  return packet;
}

}  // namespace

OutPacket SkillResetItemResult(const uint32_t character_id,
                               const bool success) {
  return ResetItemResult(opcode::Server::kSkillResetItemResult, character_id,
                         success);
}

OutPacket AbilityResetItemResult(const uint32_t character_id,
                                 const bool success) {
  return ResetItemResult(opcode::Server::kAbilityResetItemResult, character_id,
                         success);
}

OutPacket HyperSkillResetResult(const uint32_t character_id,
                                const bool success) {
  return ResetItemResult(opcode::Server::kHyperSkillResetResult, character_id,
                         success);
}

OutPacket SkillLearnItemResult(const SkillLearnItemOutcome& outcome,
                               const bool excl_request_sent) {
  OutPacket packet(opcode::Server::kSkillLearnItemResult);
  packet.Encode1(excl_request_sent ? 1 : 0);
  packet.Encode4(outcome.character_id);
  packet.Encode1(game::item::IsMasteryBookItem(outcome.item_id) ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(outcome.skill_id));
  packet.Encode4(static_cast<uint32_t>(outcome.master_level));
  packet.Encode1(outcome.used ? 1 : 0);
  packet.Encode1(outcome.success ? 1 : 0);
  return packet;
}

namespace {

OutPacket SonOfLinkedSkillHeader(
    const game::skill::SetSonOfLinkedSkillResult result,
    const int32_t original_skill_id) {
  OutPacket packet(opcode::Server::kSetSonOfLinkedSkillResult);
  packet.Encode4(std::to_underlying(result));
  packet.Encode4(static_cast<uint32_t>(original_skill_id));
  return packet;
}

}  // namespace

OutPacket SetSonOfLinkedSkillSuccess(const int32_t original_skill_id,
                                     const uint32_t target_character_id,
                                     const std::string_view target_name) {
  OutPacket packet = SonOfLinkedSkillHeader(
      game::skill::SetSonOfLinkedSkillResult::kSuccess, original_skill_id);
  packet.Encode4(target_character_id);
  packet.EncodeStr(target_name);
  return packet;
}

OutPacket SetSonOfLinkedSkillParentAlreadyExist(
    const int32_t original_skill_id, const std::string_view target_name,
    const std::string_view owner_name) {
  OutPacket packet = SonOfLinkedSkillHeader(
      game::skill::SetSonOfLinkedSkillResult::kFailParentAlreadyExist,
      original_skill_id);
  packet.EncodeStr(target_name);
  packet.EncodeStr(owner_name);
  return packet;
}

OutPacket SetSonOfLinkedSkillFailed(
    const game::skill::SetSonOfLinkedSkillResult result,
    const int32_t original_skill_id) {
  return SonOfLinkedSkillHeader(result, original_skill_id);
}

OutPacket TemporaryStatSet(const game::stat::SecondaryStat& secondary_stat,
                           const game::stat::TemporaryStats& stats,
                           const game::stat::CharacterTemporaryStatFlag& flag,
                           const game::stat::TemporaryStatClock::time_point now,
                           const QueuedSkillRecast recast) {
  OutPacket packet(opcode::Server::kTemporaryStatSet);
  secondary_stat.EncodeForLocal(packet, stats, flag, now);
  packet.Encode2(kTemporaryStatSetDelay);
  packet.Encode1(std::to_underlying(GetVolDAmeSubId(stats, flag)));
  packet.Encode1(kFullTemporaryStatViewUpdate);
  packet.Encode1(kNoExtraComboAttackSet);
  if (game::stat::HasMovingAffectingStat(flag)) {
    packet.Encode1(kUnknownSkillSecondaryStatChangedPoint);
  }
  packet.Encode4(std::to_underlying(recast));
  return packet;
}

OutPacket TemporaryStatReset(
    const game::stat::TemporaryStats& stats,
    const game::stat::CharacterTemporaryStatFlag& flag,
    const game::stat::TemporaryStatClock::time_point now) {
  OutPacket packet(opcode::Server::kTemporaryStatReset);
  flag.Encode(packet);
  stats.EncodeForLocal(packet, flag, game::stat::LocalPart::kIndieTempStat,
                       now);
  if (game::stat::HasMovingAffectingStat(flag)) {
    packet.Encode1(kUnknownSkillSecondaryStatChangedPoint);
  }
  game::stat::EncodeTemporaryStatResetTrailer(packet, flag);
  return packet;
}

OutPacket SkillUseResultPacket(const SkillUseResult result) {
  OutPacket packet(opcode::Server::kSkillUseResult);
  packet.Encode1(std::to_underlying(result));
  return packet;
}

OutPacket ResultStealSkillListRefused(
    const uint32_t target_character_id,
    const game::skill::StealSkillListResult result) {
  OutPacket packet(opcode::Server::kResultStealSkillList);
  packet.Encode1(kStealExclReset ? 1 : 0);
  packet.Encode4(target_character_id);
  packet.Encode4(std::to_underlying(result));
  return packet;
}

OutPacket ResultStealSkillList(const uint32_t target_character_id,
                               const int32_t target_job,
                               const std::span<const int32_t> skills) {
  OutPacket packet(opcode::Server::kResultStealSkillList);
  packet.Encode1(kStealExclReset ? 1 : 0);
  packet.Encode4(target_character_id);
  packet.Encode4(
      std::to_underlying(game::skill::StealSkillListResult::kSuccess));
  packet.Encode4(static_cast<uint32_t>(target_job));
  packet.Encode4(static_cast<uint32_t>(skills.size()));
  for (const int32_t skill_id : skills) {
    packet.Encode4(static_cast<uint32_t>(skill_id));
  }
  return packet;
}

OutPacket ChangeStealMemorySet(const StealMemorySet& set) {
  OutPacket packet(opcode::Server::kChangeStealMemoryResult);
  packet.Encode1(kStealExclReset ? 1 : 0);
  packet.Encode1(std::to_underlying(game::skill::ChangeStealMemoryType::kSet));
  packet.Encode4(static_cast<uint32_t>(set.job_level));
  packet.Encode4(static_cast<uint32_t>(set.slot));
  packet.Encode4(static_cast<uint32_t>(set.skill_id));
  packet.Encode4(static_cast<uint32_t>(set.level));
  packet.Encode4(static_cast<uint32_t>(set.master_level));
  return packet;
}

OutPacket ChangeStealMemoryRefused(
    const game::skill::ChangeStealMemoryType type) {
  OutPacket packet(opcode::Server::kChangeStealMemoryResult);
  packet.Encode1(kStealExclReset ? 1 : 0);
  packet.Encode1(std::to_underlying(type));
  return packet;
}

OutPacket ChangeStealMemoryRemove(const int32_t job_level, const int32_t slot) {
  OutPacket packet(opcode::Server::kChangeStealMemoryResult);
  packet.Encode1(kStealExclReset ? 1 : 0);
  packet.Encode1(
      std::to_underlying(game::skill::ChangeStealMemoryType::kRemove));
  packet.Encode4(static_cast<uint32_t>(job_level));
  packet.Encode4(static_cast<uint32_t>(slot));
  return packet;
}

OutPacket ChangeStealMemoryClearAll() {
  OutPacket packet(opcode::Server::kChangeStealMemoryResult);
  packet.Encode1(kStealUnrequestedExclReset ? 1 : 0);
  packet.Encode1(
      std::to_underlying(game::skill::ChangeStealMemoryType::kClearAll));
  return packet;
}

OutPacket ResultSetStealSkill(const int32_t memory_skill_id,
                              const int32_t stolen_skill_id) {
  OutPacket packet(opcode::Server::kResultSetStealSkill);
  packet.Encode1(kStealExclReset ? 1 : 0);
  packet.Encode1(stolen_skill_id != 0 ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(memory_skill_id));
  if (stolen_skill_id != 0) {
    packet.Encode4(static_cast<uint32_t>(stolen_skill_id));
  }
  return packet;
}

OutPacket FunckeySetByScript(const int32_t skill_id, const uint32_t key) {
  OutPacket packet(opcode::Server::kFunckeySetByScript);
  packet.Encode1(kFunckeySetMode);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode4(key);
  return packet;
}

OutPacket FunckeyResetByScript(const int32_t skill_id) {
  OutPacket packet(opcode::Server::kFunckeySetByScript);
  packet.Encode1(kFunckeyResetMode);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  return packet;
}

OutPacket ResetOnStateForOnOffSkill() {
  return OutPacket(opcode::Server::kResetOnStateForOnOffSkill);
}

OutPacket SetOffStateForOnOffSkill(const int32_t skill_id) {
  OutPacket packet(opcode::Server::kSetOffStateForOnOffSkill);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
