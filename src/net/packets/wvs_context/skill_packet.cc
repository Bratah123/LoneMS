#include "net/packets/wvs_context/skill_packet.h"

#include <cstdint>
#include <span>
#include <string_view>

#include "game/character/character_data.h"
#include "game/item/item.h"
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
// 0x16F0B50 first byte after the u16, not traced
constexpr uint8_t kUnknownTemporaryStatSetByte175 = 0;
// 0x16F0B50 byte read next: nonzero takes the CTemporaryStatView path
constexpr uint8_t kUnknownTemporaryStatSetViewByte176 = 0;
// 0x16F0B50 byte read next: shows the 1101013 view even when hidden
constexpr uint8_t kUnknownTemporaryStatSetByte177 = 0;
// 0x16F0B50 last u32: bit 0 recasts the skill at CUserLocal+55280
constexpr uint32_t kNoQueuedSkillRecast = 0;

}  // namespace

OutPacket WildHunterInfo(const game::character::WildHunterInfo& info) {
  OutPacket packet(opcode::Server::kWildHunterInfo);
  info.Encode(packet);
  return packet;
}

OutPacket ChangeSkillRecordResult(
    const std::span<const game::character::SkillRecord> skills,
    const bool excl_request_sent, const bool show_chat_log) {
  OutPacket packet(opcode::Server::kChangeSkillRecordResult);
  packet.Encode1(excl_request_sent ? 1 : 0);
  packet.Encode1(show_chat_log ? 1 : 0);
  packet.Encode1(kNotLinkedSkill ? 1 : 0);
  packet.Encode2(static_cast<uint16_t>(skills.size()));
  for (const game::character::SkillRecord& skill : skills) {
    packet.Encode4(static_cast<uint32_t>(skill.skill_id));
    packet.Encode4(static_cast<uint32_t>(skill.level));
    packet.Encode4(static_cast<uint32_t>(skill.master_level));
    packet.Encode8(static_cast<uint64_t>(
        skill.date_expire == 0
            ? kPermanentSkillFileTime
            : util::UnixMillisToFileTime(skill.date_expire)));
  }
  packet.Encode1(kUnknownSkillSecondaryStatChangedPoint);
  return packet;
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
  packet.Encode4(static_cast<uint32_t>(result));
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

OutPacket TemporaryStatSet(
    const game::stat::SecondaryStat& secondary_stat,
    const game::stat::TemporaryStats& stats,
    const game::stat::CharacterTemporaryStatFlag& flag,
    const game::stat::TemporaryStatClock::time_point now) {
  OutPacket packet(opcode::Server::kTemporaryStatSet);
  secondary_stat.EncodeForLocal(packet, stats, flag, now);
  packet.Encode2(kTemporaryStatSetDelay);
  packet.Encode1(kUnknownTemporaryStatSetByte175);
  packet.Encode1(kUnknownTemporaryStatSetViewByte176);
  packet.Encode1(kUnknownTemporaryStatSetByte177);
  if (game::stat::HasMovingAffectingStat(flag)) {
    packet.Encode1(kUnknownSkillSecondaryStatChangedPoint);
  }
  packet.Encode4(kNoQueuedSkillRecast);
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
  packet.Encode1(static_cast<uint8_t>(result));
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
