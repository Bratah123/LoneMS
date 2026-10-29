#include "net/packets/field/mob_pool_packet.h"

#include <cstdint>
#include <utility>

#include "game/field/move_path.h"
#include "game/mob/mob.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::mob_pool {

namespace {

// CMob::Init sub_AE3090 appear type for a mob the client did not have yet
constexpr game::mob::MobAppearType kControllerAppear =
    game::mob::MobAppearType::kNormal;

}  // namespace

OutPacket MobEnterField(const game::mob::Mob& mob,
                        const game::mob::MobAppearType appear) {
  OutPacket packet(opcode::Server::kMobEnterField);
  mob.EncodeEnterData(packet);
  mob.EncodeInitData(packet, appear);
  return packet;
}

OutPacket MobLeaveField(const uint32_t object_id,
                        const game::mob::MobLeaveType leave_type) {
  OutPacket packet(opcode::Server::kMobLeaveField);
  packet.Encode4(object_id);
  packet.Encode1(static_cast<uint8_t>(leave_type));
  return packet;
}

OutPacket MobStatSet(const game::mob::Mob& mob,
                     const game::mob::MobStatFlags& flags,
                     const game::mob::MobStatClock::time_point now) {
  OutPacket packet(opcode::Server::kMobStatSet);
  packet.Encode4(mob.object_id());
  mob.EncodeTemporary(packet, flags, now);
  packet.Encode2(kMobStatSetNoDelay);
  packet.Encode1(mob.calc_damage_stat_index());
  if (game::mob::HasMovementAffectingMobStat(flags)) {
    packet.Encode1(kMobStatMoveChangeSet);
  }
  return packet;
}

OutPacket MobStatReset(const game::mob::Mob& mob,
                       const game::mob::MobStatFlags& flags) {
  OutPacket packet(opcode::Server::kMobStatReset);
  packet.Encode4(mob.object_id());
  flags.Encode(packet);
  packet.Encode1(mob.calc_damage_stat_index());
  if (game::mob::HasMovementAffectingMobStat(flags)) {
    packet.Encode1(kMobStatMoveChangeReset);
  }
  return packet;
}

OutPacket MobHpIndicator(const game::mob::Mob& mob) {
  OutPacket packet(opcode::Server::kMobHPIndicator);
  packet.Encode4(mob.object_id());
  packet.Encode1(mob.hp_percent());
  return packet;
}

OutPacket MobChangeController(const game::mob::Mob& mob,
                              const game::mob::MobControllerLevel level) {
  OutPacket packet(opcode::Server::kMobChangeController);
  packet.Encode1(static_cast<uint8_t>(level));
  packet.Encode4(mob.object_id());
  if (level == game::mob::MobControllerLevel::kNone) {
    return packet;
  }
  mob.EncodeStatData(packet);
  mob.EncodeInitData(packet, kControllerAppear);
  return packet;
}

OutPacket MobCtrlAck(const game::mob::Mob& mob, const MobCtrlAckInfo& ack) {
  OutPacket packet(opcode::Server::kMobCtrlAck);
  packet.Encode4(mob.object_id());
  packet.Encode2(ack.ctrl_sn);
  packet.Encode1(ack.next_attack_possible ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(mob.mp()));
  packet.Encode1(ack.skill_command);
  packet.Encode1(ack.skill_level);
  packet.Encode4(static_cast<uint32_t>(ack.forced_attack_index));
  return packet;
}

OutPacket MobMove(const uint32_t object_id, const MobMoveInfo& move,
                  const game::field::MovePath& path) {
  OutPacket packet(opcode::Server::kMobMove);
  packet.Encode4(object_id);
  packet.Encode1(move.flags);
  packet.Encode1(move.action);
  packet.Encode4(move.target_info);
  packet.Encode1(static_cast<uint8_t>(move.multi_target.size()));
  for (const auto& [x, y] : move.multi_target) {
    packet.Encode2(static_cast<uint16_t>(x));
    packet.Encode2(static_cast<uint16_t>(y));
  }
  packet.Encode1(static_cast<uint8_t>(move.rand_times.size()));
  for (const int16_t time : move.rand_times) {
    packet.Encode2(static_cast<uint16_t>(time));
  }
  path.Encode(packet, false);
  packet.Encode1(move.unknown_after_path ? 1 : 0);
  return packet;
}

}  // namespace lonems::net::packets::mob_pool
