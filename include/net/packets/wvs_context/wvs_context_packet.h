#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_WVS_CONTEXT_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_WVS_CONTEXT_PACKET_H_

#include <cstdint>
#include <optional>
#include <string_view>

#include "game/character/character_records.h"
#include "game/character/character_stat.h"
#include "game/skill/instance_table.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

[[nodiscard]] OutPacket EventNameTag(
    const game::character::CharacterRecords& records);

[[nodiscard]] OutPacket SetExclRequestSent();

// CBattleRecordMan::SetBattleRecoveryInfo values (KMST OnStatChanged)
struct BattleRecoveryInfo {
  int32_t hp_recovery = 0;
  int32_t mp_recovery = 0;
};

// The optional tail of CWvsContext::OnStatChanged 0x170D6F0
struct StatChangedExtra {
  bool excl_request_sent = false;
  std::optional<uint8_t> secondary_stat_changed_point;
  std::optional<BattleRecoveryInfo> battle_recovery_info;
};

// CWvsContext::OnStatChanged 0x170D6F0, the stats in game::character::cs
[[nodiscard]] OutPacket StatChanged(const game::character::CharacterStat& stat,
                                    uint64_t flags,
                                    const StatChangedExtra& extra);

[[nodiscard]] OutPacket ResultInstanceTable(
    std::string_view table, int32_t row, int32_t column,
    const game::skill::InstanceTableResult& result);

// Unix millis, 0 for no show
[[nodiscard]] OutPacket UpdateMapleTvShowTime(int64_t start_millis,
                                              int64_t end_millis);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_WVS_CONTEXT_PACKET_H_
