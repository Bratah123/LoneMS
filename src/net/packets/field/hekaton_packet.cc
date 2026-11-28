#include "net/packets/field/hekaton_packet.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

#include "game/constants/boss/hekaton_constants.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::hekaton {

namespace {

// OnDoHekatonSkill 0x7FDEE0 -> ShowLockOnMissilePrepare, which never reads it
constexpr uint32_t kUnknownHekatonSkillStep = 0;
// OnDoHekatonSkill 0x7FDEE0 -> HEKATONSKILLINFO nIndex, no reader in v162
constexpr uint32_t kUnknownHekatonSkillIndex = 0;
// OnUniverseBossHPInfo 0x7FA780 reads and drops the first u32
constexpr uint32_t kUnknownBossHpHead = 0;
// OnUniverseBossHPInfo 0x7FA780 reads and drops the last u32
constexpr uint32_t kUnknownBossHpTail = 0;

OutPacket MobOrderHead(const int32_t template_id,
                       const MobOrderFromSvrMode mode) {
  OutPacket packet(opcode::Server::kMobOrderFromSvr);
  packet.Encode4(static_cast<uint32_t>(template_id));
  packet.Encode1(std::to_underlying(mode));
  return packet;
}

}  // namespace

OutPacket MobOrderAttack(const int32_t template_id, const int32_t field_skill,
                         const uint8_t attack_index) {
  OutPacket packet = MobOrderHead(template_id, MobOrderFromSvrMode::kAttack);
  packet.Encode4(static_cast<uint32_t>(field_skill));
  packet.Encode1(attack_index);
  return packet;
}

OutPacket MobOrderSweep(const int32_t template_id, const int32_t field_skill,
                        const uint8_t attack_index, const int16_t x,
                        const int16_t y, const uint16_t angle) {
  OutPacket packet = MobOrderAttack(template_id, field_skill, attack_index);
  packet.Encode2(static_cast<uint16_t>(x));
  packet.Encode2(static_cast<uint16_t>(y));
  packet.Encode2(angle);
  return packet;
}

OutPacket MobOrderSkill(const int32_t template_id, const int32_t field_skill,
                        const int32_t mob_skill, const uint8_t level) {
  OutPacket packet = MobOrderHead(template_id, MobOrderFromSvrMode::kSkill);
  packet.Encode4(static_cast<uint32_t>(field_skill));
  packet.Encode4(static_cast<uint32_t>(mob_skill));
  packet.Encode1(level);
  return packet;
}

OutPacket MobOrderSeal(const int32_t template_id, const bool sealed) {
  return MobOrderHead(template_id, sealed ? MobOrderFromSvrMode::kSeal
                                          : MobOrderFromSvrMode::kUnseal);
}

OutPacket HekatonDoSkill(const int32_t template_id, const int32_t skill,
                         std::span<const HekatonSkillPoint> points,
                         const bool with_targets) {
  points = points.first(
      std::min(points.size(), game::constants::kMaxFieldSkillPoints));
  OutPacket packet(opcode::Server::kHekatonDoSkill);
  packet.Encode4(static_cast<uint32_t>(template_id));
  packet.Encode4(static_cast<uint32_t>(skill));
  packet.Encode4(kUnknownHekatonSkillStep);
  packet.Encode4(kUnknownHekatonSkillIndex);
  packet.Encode4(static_cast<uint32_t>(points.size()));
  for (const HekatonSkillPoint& point : points) {
    packet.Encode4(static_cast<uint32_t>(point.x));
    packet.Encode4(static_cast<uint32_t>(point.y));
    if (with_targets) {
      packet.Encode4(point.target_id);
    }
  }
  return packet;
}

OutPacket HekatonReadySkill(const int32_t template_id, const int32_t skill) {
  OutPacket packet(opcode::Server::kHekatonReadySkill);
  packet.Encode4(static_cast<uint32_t>(template_id));
  packet.Encode4(static_cast<uint32_t>(skill));
  return packet;
}

OutPacket HekatonRankingInfo(const uint32_t total_users, const uint32_t my_rank,
                             const uint8_t my_world,
                             std::span<const HekatonRankingRow> rows) {
  rows = rows.first(std::min(rows.size(), game::constants::kMaxRankingRows));
  OutPacket packet(opcode::Server::kHekatonRankingInfo);
  packet.Encode4(total_users);
  packet.Encode4(static_cast<uint32_t>(rows.size()));
  packet.Encode4(my_rank);
  packet.Encode1(my_world);
  for (const HekatonRankingRow& row : rows) {
    packet.EncodeStr(row.name);
    packet.Encode1(row.world);
  }
  return packet;
}

OutPacket HekatonResultPacket(const HekatonResult result) {
  OutPacket packet(opcode::Server::kHekatonResult);
  packet.Encode4(std::to_underlying(result));
  return packet;
}

OutPacket UniverseBossHpInfo(const int64_t current_hp, const int64_t max_hp) {
  OutPacket packet(opcode::Server::kUniverseBossHPInfo);
  packet.Encode4(kUnknownBossHpHead);
  packet.Encode8(static_cast<uint64_t>(current_hp));
  packet.Encode8(static_cast<uint64_t>(max_hp));
  packet.Encode4(kUnknownBossHpTail);
  return packet;
}

}  // namespace lonems::net::packets::hekaton
