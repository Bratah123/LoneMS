#include "net/packets/field/mob_pool_packet.h"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>

#include "game/constants/mob/mob_constants.h"
#include "game/field/move_path.h"
#include "game/mob/escort.h"
#include "game/mob/mob.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_teleport.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::net::packets::mob_pool {

namespace {

// CMob::Init 0xAE3090 appear type for a mob the client did not have yet
constexpr game::mob::MobAppearType kControllerAppear =
    game::mob::MobAppearType::kNormal;

// CMob::OnAffected 0xAB8F60 user skill flag, 0 for a mob skill id
constexpr uint8_t kMobAffectedByMobSkill = 0;
// CMob::OnAffected 0xAB8F60 user skill flag, 1 for a user skill's mob effect
constexpr uint8_t kMobAffectedByUserSkill = 1;
// CMob::OnStealEffect 0xABB8F0 reads this u32 and never uses it
constexpr uint32_t kUnknownStealEffectValue = 0;
// MobStat::Reset 0xD107F0 burn removals: no reader, LP 768 empties the list
constexpr uint32_t kNoBurnedRemovals = 0;
constexpr uint8_t kMobSuspendReleased = 1;
constexpr uint8_t kMobTeleportRequestFollows = 0;
constexpr uint8_t kMobTeleportPlaySkillAfter = 1;
constexpr uint8_t kCastingBarStartSubtype = 0;
constexpr uint8_t kCastingBarEndSubtype = 1;
constexpr uint32_t kCastingBarNoFollowUpKind = 0;
constexpr uint32_t kCastingBarAttackKind = 13;
constexpr uint32_t kCastingBarSkillKind = 30;
// CMob::OnDamaged 0xAE9030 computes (100 * cur_hp) / max_hp in int32
constexpr int32_t kMaxClientDamagedByMobHp = 21'000'000;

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
  packet.Encode1(std::to_underlying(leave_type));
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
  // MobStat::Reset 0xD107F0 0xD10824 writes the total to MobStat +692
  if (flags.Test(game::mob::MobStatFlag::kBurned)) {
    packet.Encode4(static_cast<uint32_t>(mob.total_dot_count()));
    packet.Encode4(kNoBurnedRemovals);
  }
  packet.Encode1(mob.calc_damage_stat_index());
  if (game::mob::HasMovementAffectingMobStat(flags)) {
    packet.Encode1(kMobStatMoveChangeReset);
  }
  return packet;
}

field::MobHpTag MobHpTagOf(const game::mob::Mob& mob, const int32_t hp) {
  const wz::MobTemplate& mob_template = mob.mob_template();
  const auto clamp_color = [](const int32_t color) {
    return static_cast<uint8_t>(
        std::clamp<int32_t>(color, 0, std::numeric_limits<uint8_t>::max()));
  };
  return {.template_id = mob.template_id(),
          .hp = hp,
          .max_hp = mob.client_max_hp(),
          .tag_color = clamp_color(mob_template.hp_tag_color()),
          .tag_bgcolor = clamp_color(mob_template.hp_tag_bgcolor())};
}

OutPacket MobHpIndicator(const game::mob::Mob& mob) {
  OutPacket packet(opcode::Server::kMobHPIndicator);
  packet.Encode4(mob.object_id());
  packet.Encode1(mob.hp_percent());
  return packet;
}

OutPacket MobTeleport(const uint32_t object_id,
                      const game::mob::MobTeleportRequest& request) {
  OutPacket packet(opcode::Server::kMobTeleport);
  packet.Encode4(object_id);
  packet.Encode1(kMobTeleportRequestFollows);
  packet.Encode4(request.type);
  if (request.type == game::mob::kMobTeleportAwayFromNearerEdge) {
    packet.Encode4(static_cast<uint32_t>(request.distance));
  } else if (game::mob::IsMobTeleportToPointType(request.type)) {
    packet.Encode4(static_cast<uint32_t>(request.x));
    packet.Encode4(static_cast<uint32_t>(request.y));
  }
  return packet;
}

OutPacket MobSkillAfterAction(const uint32_t object_id) {
  OutPacket packet(opcode::Server::kMobTeleport);
  packet.Encode4(object_id);
  packet.Encode1(kMobTeleportPlaySkillAfter);
  return packet;
}

OutPacket MobOnekillDamage(const uint32_t object_id) {
  OutPacket packet(opcode::Server::kMobOnekillDamage);
  packet.Encode4(object_id);
  return packet;
}

OutPacket MobBreakDownTimeZoneTimeOut(const uint32_t object_id) {
  OutPacket packet(opcode::Server::kBreakDownTimeZoneTimeOut);
  packet.Encode4(object_id);
  return packet;
}

OutPacket MobLtrbDamageSkill(const uint32_t object_id, const int32_t skill,
                             const int32_t level) {
  OutPacket packet(opcode::Server::kMobLtrbDamageSkill);
  packet.Encode4(object_id);
  packet.Encode4(static_cast<uint32_t>(skill));
  packet.Encode4(static_cast<uint32_t>(level));
  return packet;
}

OutPacket MobSuspendReset(const uint32_t object_id) {
  OutPacket packet(opcode::Server::kMobSuspendReset);
  packet.Encode4(object_id);
  packet.Encode1(kMobSuspendReleased);
  return packet;
}

OutPacket MobSpeaking(const uint32_t object_id, const uint32_t speak_index,
                      const uint32_t string_index) {
  OutPacket packet(opcode::Server::kMobSpeaking);
  packet.Encode4(object_id);
  packet.Encode4(speak_index);
  packet.Encode4(string_index);
  return packet;
}

OutPacket MobAffected(const uint32_t object_id, const int32_t skill,
                      const int32_t level) {
  OutPacket packet(opcode::Server::kMobAffected);
  packet.Encode4(object_id);
  // CMob::ShowAffectedSkill 0xAD1AC0 takes the level from bits 16+ only
  packet.Encode4(
      static_cast<uint32_t>(game::mob::MobSkillReason(skill, level)));
  packet.Encode2(static_cast<uint16_t>(kMobAffectedNoDelay));
  packet.Encode1(kMobAffectedByMobSkill);
  packet.Encode4(static_cast<uint32_t>(level));
  return packet;
}

OutPacket MobAffectedByUserSkill(const uint32_t object_id, const int32_t skill,
                                 const int32_t level) {
  OutPacket packet(opcode::Server::kMobAffected);
  packet.Encode4(object_id);
  packet.Encode4(static_cast<uint32_t>(skill));
  packet.Encode2(static_cast<uint16_t>(kMobAffectedNoDelay));
  packet.Encode1(kMobAffectedByUserSkill);
  packet.Encode4(static_cast<uint32_t>(level));
  return packet;
}

OutPacket MobStealEffect(const uint32_t object_id) {
  OutPacket packet(opcode::Server::kMobStealEffect);
  packet.Encode4(object_id);
  packet.Encode4(kUnknownStealEffectValue);
  return packet;
}

OutPacket MobCatchEffect(const uint32_t object_id, const bool success) {
  OutPacket packet(opcode::Server::kMobCatchEffect);
  packet.Encode4(object_id);
  packet.Encode1(success ? 1 : 0);
  packet.Encode1(kCatchEffectImmediate);
  return packet;
}

OutPacket MobDamaged(const game::mob::Mob& mob, const int32_t amount,
                     const MobDamagedType type) {
  OutPacket packet(opcode::Server::kMobDamaged);
  packet.Encode4(mob.object_id());
  packet.Encode1(std::to_underlying(type));
  packet.Encode4(static_cast<uint32_t>(amount));
  if (mob.mob_template().damaged_by_mob() != 0 ||
      game::mob::IsMinionTemplate(mob.template_id())) {
    int32_t cur_hp = std::max(mob.client_hp(), 0);
    int32_t max_hp = mob.client_max_hp();
    if (max_hp > kMaxClientDamagedByMobHp) {
      const int32_t scaled = static_cast<int32_t>(
          int64_t{cur_hp} * kMaxClientDamagedByMobHp / max_hp);
      cur_hp = cur_hp > 0 ? std::clamp(scaled, 1, kMaxClientDamagedByMobHp) : 0;
      max_hp = kMaxClientDamagedByMobHp;
    }
    packet.Encode4(static_cast<uint32_t>(cur_hp));
    packet.Encode4(static_cast<uint32_t>(max_hp));
  }
  return packet;
}

OutPacket MobAttackedByMob(const uint32_t object_id, const int8_t attack,
                           const int32_t damage,
                           const int32_t attacker_template_id,
                           const bool left) {
  OutPacket packet(opcode::Server::kMobAttackedByMob);
  packet.Encode4(object_id);
  packet.Encode1(static_cast<uint8_t>(attack));
  packet.Encode4(static_cast<uint32_t>(damage));
  packet.Encode4(static_cast<uint32_t>(attacker_template_id));
  packet.Encode1(left ? 1 : 0);
  return packet;
}

OutPacket MobChangeController(const game::mob::Mob& mob,
                              const game::mob::MobControllerLevel level) {
  OutPacket packet(opcode::Server::kMobChangeController);
  packet.Encode1(std::to_underlying(level));
  packet.Encode4(mob.object_id());
  if (level == game::mob::MobControllerLevel::kNone) {
    return packet;
  }
  mob.EncodeStatData(packet);
  mob.EncodeInitData(
      packet, mob.IsBlackMob() ? mob.enter_appear_type() : kControllerAppear);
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
  if (const std::span<const uint8_t> raw = path.raw_without_trailer();
      !raw.empty()) {
    packet.EncodeBuffer(raw);
  } else {
    path.Encode(packet, false);
  }
  packet.Encode1(move.unknown_after_path ? 1 : 0);
  return packet;
}

OutPacket MobAttackBlock(const uint32_t object_id,
                         const uint32_t blocked_attacks) {
  OutPacket packet(opcode::Server::kMobAttackBlock);
  packet.Encode4(object_id);
  packet.Encode4(static_cast<uint32_t>(std::popcount(blocked_attacks)));
  for (uint32_t left = blocked_attacks; left != 0; left &= left - 1) {
    packet.Encode4(static_cast<uint32_t>(std::countr_zero(left)));
  }
  return packet;
}

OutPacket MobSpecialEffectBySkill(const uint32_t object_id,
                                  const int32_t skill_id,
                                  const uint32_t character_id,
                                  const uint16_t delay) {
  OutPacket packet(opcode::Server::kMobSpecialEffectBySkill);
  packet.Encode4(object_id);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode4(character_id);
  packet.Encode2(delay);
  return packet;
}

OutPacket MobTimeResist(const uint32_t object_id, const int32_t skill_id,
                        const uint16_t seconds, const uint32_t character_id) {
  OutPacket packet(opcode::Server::kMobTimeResist);
  packet.Encode4(object_id);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode2(seconds);
  packet.Encode4(character_id);
  return packet;
}

OutPacket MobDamageShareInfoToLocal(
    const uint32_t object_id, const game::mob::DamageShareReport& report) {
  OutPacket packet(opcode::Server::kMobDamageShareInfoToLocal);
  packet.Encode4(object_id);
  packet.Encode1(report.inside ? 1 : 0);
  packet.Encode1(report.count);
  return packet;
}

OutPacket MobDamageShareInfoToRemote(const uint32_t object_id,
                                     const uint8_t count) {
  OutPacket packet(opcode::Server::kMobDamageShareInfoToRemote);
  packet.Encode4(object_id);
  packet.Encode1(count);
  return packet;
}

namespace {

// CMob::OnEscortFullPath 0xAB4A30 count 0 empties the path, the mob stands
constexpr uint32_t kEmptyEscortPath = 0;
// CMob::OnEscortFullPath 0xAB4A30 -> m_nCurrentDestIndex of an empty path
constexpr uint32_t kEmptyEscortPathDestIndex = 0;
// CMob::OnEscortFullPath 0xAB4D21 stop_with_time, never set on an empty path
constexpr uint8_t kEmptyEscortPathStopped = 0;
// CMob::OnEscortFullPath 0xAB4D9E stop_no_time. The server times every stop
constexpr uint8_t kEscortStoppedUntimed = 0;

[[nodiscard]] uint32_t EscortMillis(const std::chrono::milliseconds time) {
  return static_cast<uint32_t>(std::max<int64_t>(time.count(), 0));
}

}  // namespace

OutPacket MobRequestResultEscortInfo(
    const game::mob::Mob& mob, const game::mob::Escort& escort,
    const game::mob::EscortClock::time_point now) {
  OutPacket packet(opcode::Server::kMobRequestResultEscortInfo);
  packet.Encode4(mob.object_id());
  const game::mob::EscortProgress& progress = escort.progress;
  const game::mob::EscortRoute& route = escort.route;
  if (progress.phase() == game::mob::EscortPhase::kArrived ||
      route.size() == 0) {
    packet.Encode4(kEmptyEscortPath);
    packet.Encode4(static_cast<uint32_t>(mob.x()));
    packet.Encode4(static_cast<uint32_t>(mob.y()));
    packet.Encode4(kEmptyEscortPathDestIndex);
    packet.Encode1(kEmptyEscortPathStopped);
    packet.Encode1(kEscortStoppedUntimed);
    return packet;
  }
  packet.Encode4(static_cast<uint32_t>(route.size()));
  const int32_t dest = progress.dest_index();
  const wz::EscortNode& old_dest =
      route.node(dest > 0 ? static_cast<size_t>(dest - 1) : 0);
  packet.Encode4(static_cast<uint32_t>(old_dest.x));
  packet.Encode4(static_cast<uint32_t>(old_dest.y));
  for (const wz::EscortNode* node : route.nodes()) {
    packet.Encode4(static_cast<uint32_t>(node->x));
    packet.Encode4(static_cast<uint32_t>(node->y));
    packet.Encode4(static_cast<uint32_t>(std::to_underlying(node->attr)));
    if (node->attr == wz::EscortNodeAttr::kStop) {
      packet.Encode4(
          EscortMillis(std::chrono::seconds(node->stop.stop_duration)));
    }
  }
  packet.Encode4(static_cast<uint32_t>(dest));
  const bool stopped = progress.phase() == game::mob::EscortPhase::kStopped;
  packet.Encode1(stopped ? 1 : 0);
  if (stopped) {
    packet.Encode4(
        EscortMillis(std::chrono::duration_cast<std::chrono::milliseconds>(
            progress.stop_end() - now)));
  }
  packet.Encode1(kEscortStoppedUntimed);
  return packet;
}

OutPacket MobEscortStopEndPermmision(const uint32_t object_id) {
  OutPacket packet(opcode::Server::kMobEscortStopEndPermmision);
  packet.Encode4(object_id);
  return packet;
}

OutPacket MobEscortStopSay(const uint32_t object_id,
                           const MobEscortStopSayInfo& line) {
  OutPacket packet(opcode::Server::kMobEscortStopSay);
  packet.Encode4(object_id);
  packet.Encode4(EscortMillis(line.time));
  packet.Encode4(static_cast<uint32_t>(line.chat_balloon));
  packet.Encode1(line.no_balloon ? 1 : 0);
  packet.Encode1(line.say.empty() ? 0 : 1);
  if (!line.say.empty()) {
    packet.EncodeStr(line.say);
    packet.Encode4(static_cast<uint32_t>(line.act));
  }
  return packet;
}

OutPacket MobEscortReturnBefore(const uint32_t object_id,
                                const int32_t dest_index) {
  OutPacket packet(opcode::Server::kMobEscortReturnBefore);
  packet.Encode4(object_id);
  packet.Encode4(static_cast<uint32_t>(dest_index));
  return packet;
}

OutPacket MobNextAttack(const uint32_t object_id, const int32_t attack_index) {
  OutPacket packet(opcode::Server::kMobNextAttack);
  packet.Encode4(object_id);
  packet.Encode4(static_cast<uint32_t>(attack_index + 1));
  return packet;
}

OutPacket MobSetAfterAttack(const uint32_t object_id,
                            const int16_t attack_index,
                            const uint32_t trigger_action, const uint8_t left) {
  OutPacket packet(opcode::Server::kMobSetAfterAttack);
  packet.Encode4(object_id);
  packet.Encode2(static_cast<uint16_t>(attack_index));
  packet.Encode4(trigger_action);
  packet.Encode1(left);
  return packet;
}

MobCastingBarStartInfo MobCastingBarStartOf(
    const std::chrono::milliseconds casting, const bool hide_bar) {
  return MobCastingBarStartInfo{
      .style = game::constants::kCastingBarStyle,
      .casting = casting,
      .gauge_type = game::constants::kCastingBarGaugeType,
      .hide_bar = hide_bar};
}

OutPacket MobCastingBarStart(const uint32_t object_id,
                             const MobCastingBarStartInfo& start) {
  OutPacket packet(opcode::Server::kCastingBarSkill);
  packet.Encode4(object_id);
  packet.Encode1(kCastingBarStartSubtype);
  packet.Encode4(start.style);
  packet.Encode4(static_cast<uint32_t>(
      std::clamp<int64_t>(start.casting.count(), 0,
                          std::numeric_limits<int32_t>::max())));
  packet.Encode1(start.gauge_type);
  packet.Encode1(start.hide_bar ? 1 : 0);
  return packet;
}

OutPacket MobCastingBarEnd(const uint32_t object_id,
                           const MobCastingBarEndInfo& end) {
  OutPacket packet(opcode::Server::kCastingBarSkill);
  packet.Encode4(object_id);
  packet.Encode1(kCastingBarEndSubtype);
  packet.Encode1(end.success ? 1 : 0);
  switch (end.kind) {
    case game::mob::MobCastingFollowUpKind::kAttack:
      packet.Encode4(kCastingBarAttackKind);
      packet.Encode4(static_cast<uint32_t>(end.attack_index));
      break;
    case game::mob::MobCastingFollowUpKind::kSkill:
      packet.Encode4(kCastingBarSkillKind);
      packet.Encode4(static_cast<uint32_t>(end.skill_id));
      packet.Encode4(static_cast<uint32_t>(end.skill_level));
      break;
    case game::mob::MobCastingFollowUpKind::kNone:
      packet.Encode4(kCastingBarNoFollowUpKind);
      break;
  }
  return packet;
}

OutPacket MobForcedAction(const uint32_t object_id) {
  OutPacket packet(opcode::Server::kMobForcedAction);
  packet.Encode4(object_id);
  return packet;
}

// CMob::OnForcedSkillAction 0xAE2040
OutPacket MobForcedSkillAction(const uint32_t object_id, const int32_t skill,
                               const int32_t level) {
  OutPacket packet(opcode::Server::kMobForcedSkillAction);
  packet.Encode4(object_id);
  packet.Encode4(static_cast<uint32_t>(skill));
  packet.Encode4(static_cast<uint32_t>(level));
  return packet;
}

OutPacket MobLaserControl(const uint32_t object_id, const int32_t angle,
                          const int32_t step, const bool increasing) {
  OutPacket packet(opcode::Server::kMobLaserControl);
  packet.Encode4(object_id);
  packet.Encode4(static_cast<uint32_t>(angle));
  packet.Encode4(static_cast<uint32_t>(step));
  packet.Encode1(increasing ? 1 : 0);
  return packet;
}

OutPacket MobSkillDelay(const uint32_t object_id, const int32_t delay_ms,
                        const int32_t skill, const int32_t level,
                        const int32_t sequence_delay_ms,
                        const std::span<const MobSkillDelayRect> rects) {
  OutPacket packet(opcode::Server::kMobSkillDelay);
  packet.Encode4(object_id);
  packet.Encode4(static_cast<uint32_t>(delay_ms));
  packet.Encode4(static_cast<uint32_t>(skill));
  packet.Encode4(static_cast<uint32_t>(level));
  packet.Encode4(static_cast<uint32_t>(sequence_delay_ms));
  packet.Encode4(static_cast<uint32_t>(rects.size()));
  for (const MobSkillDelayRect& rect : rects) {
    packet.Encode4(static_cast<uint32_t>(rect.left));
    packet.Encode4(static_cast<uint32_t>(rect.top));
    packet.Encode4(static_cast<uint32_t>(rect.right));
    packet.Encode4(static_cast<uint32_t>(rect.bottom));
  }
  return packet;
}

namespace {

constexpr uint8_t kBounceAttackAfterConvex = 1;
constexpr uint8_t kBounceAttackFreeBalls = 0;

[[nodiscard]] bool BounceAttackHasSlipperSpeeds(const int32_t skill,
                                                const int32_t level) {
  return skill == std::to_underlying(game::mob::MobSkillId::kBounceAttack) &&
         (level == game::mob::kBounceAttackSlipperLevelLow ||
          level == game::mob::kBounceAttackSlipperLevelHigh);
}

void EncodeBounceAttackHead(OutPacket& packet, const uint32_t object_id,
                            const int32_t skill, const int32_t level,
                            const uint8_t after_convex) {
  packet.Encode4(object_id);
  packet.Encode4(static_cast<uint32_t>(skill));
  packet.Encode4(static_cast<uint32_t>(level));
  packet.Encode1(after_convex);
}

}

OutPacket BounceAttackDrop(const uint32_t object_id,
                           const BounceAttackDropInfo& info) {
  OutPacket packet(opcode::Server::kBounceAttackSkill);
  EncodeBounceAttackHead(packet, object_id, info.skill, info.level,
                         kBounceAttackAfterConvex);
  packet.Encode4(static_cast<uint32_t>(info.ball_ids.size()));
  packet.Encode1(info.use_ing_art ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(info.y_offset));
  packet.Encode4(static_cast<uint32_t>(info.density));
  packet.Encode4(static_cast<uint32_t>(info.friction));
  packet.Encode4(static_cast<uint32_t>(info.restitution));
  packet.Encode4(static_cast<uint32_t>(info.lifetime_ms));
  for (const uint32_t ball_id : info.ball_ids) {
    packet.Encode4(ball_id);
  }
  return packet;
}

OutPacket BounceAttackBalls(const uint32_t object_id,
                            const BounceAttackBallInfo& info) {
  OutPacket packet(opcode::Server::kBounceAttackSkill);
  EncodeBounceAttackHead(packet, object_id, info.skill, info.level,
                         kBounceAttackFreeBalls);
  packet.Encode4(static_cast<uint32_t>(info.x));
  packet.Encode4(static_cast<uint32_t>(info.y));
  packet.Encode4(static_cast<uint32_t>(info.balls.size()));
  for (const BounceAttackBall& ball : info.balls) {
    packet.Encode4(ball.ball_id);
    packet.Encode4(static_cast<uint32_t>(ball.vx));
    packet.Encode4(static_cast<uint32_t>(ball.vy));
  }
  packet.Encode4(static_cast<uint32_t>(info.friction));
  packet.Encode4(static_cast<uint32_t>(info.restitution));
  packet.Encode4(static_cast<uint32_t>(info.lifetime_ms));
  packet.Encode4(static_cast<uint32_t>(info.start_delay_ms));
  packet.Encode1(info.no_gravity ? 1 : 0);
  packet.Encode1(info.extended ? 1 : 0);
  if (BounceAttackHasSlipperSpeeds(info.skill, info.level)) {
    packet.Encode4(static_cast<uint32_t>(info.slipper_first));
    packet.Encode4(static_cast<uint32_t>(info.slipper_second));
  }
  if (info.extended) {
    packet.Encode4(static_cast<uint32_t>(info.growth));
    packet.Encode4(static_cast<uint32_t>(info.max_scale));
    packet.Encode4(static_cast<uint32_t>(info.radius_trim));
    packet.Encode4(static_cast<uint32_t>(info.spin));
  }
  return packet;
}

}  // namespace lonems::net::packets::mob_pool
