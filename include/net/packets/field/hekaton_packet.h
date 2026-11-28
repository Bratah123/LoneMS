#ifndef LONEMS_NET_PACKETS_FIELD_HEKATON_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_HEKATON_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "net/packet.h"

namespace lonems::net::packets::hekaton {

// The mode byte of LP 408 (CField_Hekaton::OnMobOrderFromSvr 0x7FE870)
enum class MobOrderFromSvrMode : uint8_t {
  kAttack = 1,
  kSkill = 2,
  kSeal = 3,
  kUnseal = 4,
};

// LP 960, CField_Hekaton::OnHekatonResult 0x7FF220: nonzero plays a voice
enum class HekatonResult : uint32_t {
  kNone = 0,
  kPlayVoice = 1,
};

struct HekatonSkillPoint {
  int32_t x = 0;
  int32_t y = 0;
  // Read only for skills 1011 and 1012
  uint32_t target_id = 0;
};

struct HekatonRankingRow {
  std::string_view name;
  uint8_t world = 0;
};

// CField_Hekaton::OnMobOrderFromSvr 0x7FE870. The sweep adds point and angle
[[nodiscard]] OutPacket MobOrderAttack(int32_t template_id, int32_t field_skill,
                                       uint8_t attack_index);
[[nodiscard]] OutPacket MobOrderSweep(int32_t template_id, int32_t field_skill,
                                      uint8_t attack_index, int16_t x,
                                      int16_t y, uint16_t angle);
// An animation with no hit
[[nodiscard]] OutPacket MobOrderSkill(int32_t template_id, int32_t field_skill,
                                      int32_t mob_skill, uint8_t level);
// LP 408 mode 3 / 4
[[nodiscard]] OutPacket MobOrderSeal(int32_t template_id, bool sealed);
// LP 957 CField_Hekaton::OnDoHekatonSkill 0x7FDEE0
[[nodiscard]] OutPacket HekatonDoSkill(
    int32_t template_id, int32_t skill,
    std::span<const HekatonSkillPoint> points, bool with_targets);
// LP 958 CField_Hekaton::OnHekatonReadySkill 0x7F92B0
[[nodiscard]] OutPacket HekatonReadySkill(int32_t template_id, int32_t skill);
// LP 959 CField_Hekaton::OnHekatonRankingInfo 0x7FCFF0, at most 30 rows
[[nodiscard]] OutPacket HekatonRankingInfo(
    uint32_t total_users, uint32_t my_rank, uint8_t my_world,
    std::span<const HekatonRankingRow> rows);
// LP 960
[[nodiscard]] OutPacket HekatonResultPacket(HekatonResult result);
// LP 963 CField_Hekaton::OnUniverseBossHPInfo 0x7FA780
[[nodiscard]] OutPacket UniverseBossHpInfo(int64_t current_hp, int64_t max_hp);

}  // namespace lonems::net::packets::hekaton

#endif  // LONEMS_NET_PACKETS_FIELD_HEKATON_PACKET_H_
