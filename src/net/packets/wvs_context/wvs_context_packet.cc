#include "net/packets/wvs_context/wvs_context_packet.h"

#include <cstdint>
#include <string_view>

#include "game/character/character_records.h"
#include "game/character/character_stat.h"
#include "game/skill/instance_table.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "util/time.h"

namespace lonems::net::packets::wvs_context {

namespace {

// CWvsContext+30676 / +30684 start zeroed. 0 to 0 never contains now
constexpr int64_t kUnsetMapleTvShowTime = 0;

}  // namespace

// CWvsContext::OnEventNameTag 0x168BDA0
OutPacket EventNameTag(const game::character::CharacterRecords& records) {
  OutPacket packet(opcode::Server::kEventNameTag);
  for (uint8_t category = 0;
       category < game::character::kEventNameTagCategoryCount; ++category) {
    game::character::GetEventNameTag(records, category).Encode(packet);
  }
  return packet;
}

// CWvsContext::OnPacket 0x16C6B90 case 240 calls SetExclRequestSent(0)
OutPacket SetExclRequestSent() {
  return OutPacket(opcode::Server::kSetExclRequestSent);
}

// The two tail blocks are KMST SetSecondaryStatChangedPoint and recovery
OutPacket StatChanged(const game::character::CharacterData& character,
                      const uint64_t flags, const StatChangedExtra& extra) {
  OutPacket packet(opcode::Server::kStatChanged);
  packet.Encode1(extra.excl_request_sent ? 1 : 0);
  const game::character::CharacterStat& stat = character.character_stat();
  stat.EncodeChangeStat(packet, flags, character.MakeCharacterCard());
  stat.EncodeChangeMixHairStat(packet);
  packet.Encode1(extra.secondary_stat_changed_point ? 1 : 0);
  if (extra.secondary_stat_changed_point) {
    packet.Encode1(*extra.secondary_stat_changed_point);
  }
  packet.Encode1(extra.battle_recovery_info ? 1 : 0);
  if (extra.battle_recovery_info) {
    packet.Encode4(
        static_cast<uint32_t>(extra.battle_recovery_info->hp_recovery));
    packet.Encode4(
        static_cast<uint32_t>(extra.battle_recovery_info->mp_recovery));
  }
  return packet;
}

// CWvsContext::OnResultInstanceTable 0x1720430
OutPacket ResultInstanceTable(const std::string_view table, const int32_t row,
                              const int32_t column,
                              const game::skill::InstanceTableResult& result) {
  OutPacket packet(opcode::Server::kResultInstanceTable);
  packet.EncodeStr(table);
  packet.Encode4(static_cast<uint32_t>(row));
  packet.Encode4(static_cast<uint32_t>(column));
  packet.Encode1(result.right_result ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(result.value));
  return packet;
}

// CWvsContext::OnUpdateMapleTVShowTime 0x1663A80 reads two raw FILETIMEs
OutPacket UpdateMapleTvShowTime(const int64_t start_millis,
                                const int64_t end_millis) {
  OutPacket packet(opcode::Server::kUpdateMapleTvShowTime);
  packet.Encode8(static_cast<uint64_t>(
      util::ToFileTime(start_millis, kUnsetMapleTvShowTime)));
  packet.Encode8(static_cast<uint64_t>(
      util::ToFileTime(end_millis, kUnsetMapleTvShowTime)));
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
