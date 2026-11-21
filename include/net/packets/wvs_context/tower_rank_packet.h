#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_TOWER_RANK_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_TOWER_RANK_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

struct TowerResult {
  uint32_t floor = 0;
  uint32_t time_sec = 0;
  uint32_t seed_point = 0;
  uint32_t exp = 0;
  int32_t box_item_id = 0;
  bool best = false;
};

[[nodiscard]] OutPacket TowerResultUIOpen(const TowerResult& result);

// GW_TowerScoreEntry. The client drops an entry whose character id is 0
struct TowerScoreEntry {
  uint32_t character_id = 0;
  uint32_t account_id = 0;
  std::string_view character_name;
  uint32_t floor = 0;
  uint64_t score_time = 0;
  int64_t record_time = 0;

  void Encode(OutPacket& packet) const;
};

[[nodiscard]] OutPacket TopTowerRankResult(
    std::span<const TowerScoreEntry> entries);
[[nodiscard]] OutPacket FriendTowerRankResult(
    std::span<const TowerScoreEntry> entries);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_TOWER_RANK_PACKET_H_
